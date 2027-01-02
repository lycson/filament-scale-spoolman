#include "App.h"
#include "Spoolman.h"
#include "AutoWeigh.h"
#include "DisplayMenu.h"
#include "web/SpoolmanPages.h"
#include <LittleFS.h>
#include <deque>

namespace {
constexpr size_t PAGE_SIZE=10;     // klein halten: jede Seite liegt kurz komplett im RAM
constexpr size_t MAX_SPOOLS=300;
constexpr uint32_t MIN_HEAP=32000;  // Reserve für Netzwerk und Weboberfläche
constexpr uint8_t MAX_TRIES=3;
constexpr uint32_t REFRESH_MS=30000, RETRY_MS=10000;
constexpr float MIN_GROSS_G=5.0F;
constexpr float EMPTY_TOLERANCE_G=3.0F;  // darunter kann keine Spule liegen
// Zusatzfeld für Spoolman-Versionen ohne eigene Tag-Schnittstelle.
constexpr char FIELD[]="nfc_id";
// Platzhalter für neue Rollen. Das richtige Filament wählt man danach in Spoolman.
constexpr char NEW_DE[]="Neue Rolle",NEW_EN[]="New spool";
bool isNewName(const String &name) { return name==NEW_DE || name==NEW_EN; }

// Hersteller, Material, Lagerort usw. wiederholen sich bei vielen Spulen. Jeder
// Text liegt deshalb nur einmal im Speicher. Nur der Netzwerk-Task (und der Start
// davor) legt neue an; vorhandene bleiben unverändert und an ihrem Platz.
class SharedText {
public:
  SharedText(const char *s=""):text(&find(s)) {}
  SharedText(const String &s):text(&find(s.c_str())) {}
  operator const String&() const { return *text; }
  const String &str() const { return *text; }
  size_t length() const { return text->length(); }
private:
  static const String &find(const char *s) {
    static std::deque<String> texts;
    for(const auto &t:texts)if(t==s)return t;
    texts.push_back(s);
    return texts.back();
  }
  const String *text;
};
struct Spool {
  int id=0;
  SharedText maker,material,name,color="#64748b";
  float remaining=0,tare=0,used=0;
  bool hasRemaining=false,hasTare=false;
  SharedText location;
  int nozzle=0,bed=0;        // Grad Celsius, 0 = nicht eingetragen
  uint32_t lastUsed=0;       // UTC-Sekunden
  std::vector<String> tags,fieldTags;  // UIDs: Großbuchstaben, ohne Trennzeichen
};
enum class Kind : uint8_t { None, Weigh, Link, Unlink, Create };
struct Job {
  Kind kind=Kind::None;
  String tag;
  int spool=0;
  float gross=0,used=0;
  uint8_t tries=0;
  bool created=false;        // Spule wurde eben erst für diesen Tag angelegt
};
// Wiegung, die Spoolman noch nicht bestätigt hat. "used" ist der Verbrauch in
// Spoolman zum Zeitpunkt der Wiegung und erkennt spätere Änderungen.
struct Pending {
  int spool;
  String tag;
  float gross,used;
  String problem;            // nicht leer: nicht mehr senden, neu wiegen
};
constexpr size_t MAX_PENDING=100;
constexpr uint32_t CACHE_MS=300000;
constexpr size_t CACHE_UNTAGGED=50;
constexpr char PENDING_FILE[]="/pending.json",CACHE_FILE[]="/spools.json";

String base;                 // nach dem Start unverändert, daher ohne Sperre lesbar
std::deque<Spool> spools;    // nach Nummer sortiert; kein vector, der bräuchte große Blöcke
std::vector<Pending> pending;
bool storage=false,cached=false;
uint32_t cacheHash=0;
String cacheTags;
uint32_t cacheAt=0;
Job job;
bool ready=false,failed=false,truncated=false,refreshNow=false,repaint=false;
String message;
String resultTag,resultText;
String reportedTag;          // zuletzt an Spoolman gemeldeter Tag
bool scanSupported=true;     // erst ab Spoolman-Versionen mit Tag-Schnittstelle
bool resultOk=false;

String normalizeUid(const String &text) {
  String uid;
  for(char c:text)if(isxdigit((unsigned char)c))uid+=char(toupper((unsigned char)c));
  return uid;
}
// Interne ID der Waage "UID-04a2b3" <-> UID in Spoolman "04A2B3".
String uidOf(const String &tag) { return tag.startsWith("UID-")?normalizeUid(tag.substring(4)):String(); }
String tagOf(String uid) { uid.toLowerCase();return "UID-"+uid; }

bool contains(const std::vector<String> &list,const String &uid) {
  for(const auto &item:list)if(item==uid)return true;
  return false;
}
Spool *spoolById(int id);
Spool *spoolForTag(const String &tag) {
  if(isManualTag(tag))return spoolById(tag.substring(3).toInt());
  const String uid=uidOf(tag);
  if(uid.length())for(auto &s:spools)if(contains(s.tags,uid) || contains(s.fieldTags,uid))return &s;
  return nullptr;
}
Spool *spoolById(int id) {
  for(auto &s:spools)if(s.id==id)return &s;
  return nullptr;
}

// Die LCD-Schrift kennt nur ASCII.
String ascii(String s) {
  const char *map[][2]={{"ä","ae"},{"ö","oe"},{"ü","ue"},{"Ä","Ae"},{"Ö","Oe"},{"Ü","Ue"},{"ß","ss"}};
  for(auto &m:map)s.replace(m[0],m[1]);
  String out;
  for(char c:s)if((unsigned char)c>=32 && (unsigned char)c<127)out+=c;
  return out;
}

std::vector<String> parseField(const char *encoded) {
  // Zusatzfelder enthalten JSON-codierten Text, z. B. "\"04A2,04B7\"".
  std::vector<String> list;
  JsonDocument d;
  if(!encoded || deserializeJson(d,encoded) || !d.is<const char*>())return list;
  String text=d.as<String>();
  int start=0;
  while(start<int(text.length())) {
    int end=text.indexOf(',',start);
    if(end<0)end=text.length();
    String uid=normalizeUid(text.substring(start,end));
    if(uid.length())list.push_back(uid);
    start=end+1;
  }
  return list;
}

void addSpoolFilter(JsonObject f) {
  for(auto k:{"id","remaining_weight","spool_weight","used_weight","location","last_used"})f[k]=true;
  f["extra"][FIELD]=true;
  f["tags"][0]["uid"]=true;
  JsonObject filament=f["filament"].to<JsonObject>();
  for(auto k:{"name","material","color_hex","multi_color_hexes","spool_weight","settings_extruder_temp","settings_bed_temp"})filament[k]=true;
  filament["vendor"]["name"]=true;
  filament["vendor"]["empty_spool_weight"]=true;
}

// "2027-01-02T13:11:45Z" -> Sekunden seit 1970. Spoolman liefert immer UTC.
uint32_t parseUtc(const char *text) {
  int y,m,d,h,min;
  if(sscanf(text,"%d-%d-%dT%d:%d",&y,&m,&d,&h,&min)!=5 || y<1970 || m<1 || m>12)return 0;
  if(m<3) { y--;m+=12; }
  const int64_t days=365LL*y+y/4-y/100+y/400+(153*(m-3)+2)/5+d-719469;
  return uint32_t(days*86400+h*3600+min*60);
}

Spool parseSpool(JsonObject o) {
  Spool s;
  JsonObject f=o["filament"];
  s.id=o["id"]|0;
  s.name=SharedText(f["name"]|"");
  s.material=SharedText(f["material"]|"");
  s.maker=SharedText(f["vendor"]["name"]|"");
  String color=f["color_hex"]|"";
  if(!color.length())color=f["multi_color_hexes"]|"";
  color.replace("#","");
  color=color.substring(0,6);
  if(color.length()==6 && normalizeUid(color).length()==6)s.color="#"+color;
  s.hasRemaining=o["remaining_weight"].is<float>();
  s.remaining=o["remaining_weight"]|0.0F;
  s.used=o["used_weight"]|0.0F;
  s.location=SharedText(o["location"]|"");
  s.nozzle=f["settings_extruder_temp"]|0;
  s.bed=f["settings_bed_temp"]|0;
  s.lastUsed=parseUtc(o["last_used"]|"");
  // Gleiche Reihenfolge wie Spoolman: Spule, Filament, Hersteller. 0 ist gültig.
  for(JsonVariant v:{JsonVariant(o["spool_weight"]),JsonVariant(f["spool_weight"]),
                     JsonVariant(f["vendor"]["empty_spool_weight"])})
    if(v.is<float>()) { s.tare=v.as<float>();s.hasTare=true;break; }
  for(JsonObject t:o["tags"].as<JsonArray>()) {
    String uid=normalizeUid(t["uid"]|"");
    if(uid.length())s.tags.push_back(uid);
  }
  s.fieldTags=parseField(o["extra"][FIELD]|(const char*)nullptr);
  return s;
}

struct Reply {
  int status=0;
  bool parsed=false;
  bool missingRoute=false;  // Endpunkt gibt es in dieser Spoolman-Version nicht
  String error;
};
// Nur im Netzwerk-Task und ohne InventoryLock aufrufen.
// HTTPClient wartet beim Lesen der Kopfzeilen ohne Pause. Stockt Spoolman dort,
// käme der Leerlauf-Task nicht mehr dran und der Watchdog startet den ESP32 neu.
struct PatientClient : WiFiClient {
  using WiFiClient::read;
  int read() override {
    const int c=WiFiClient::read();
    if(c<0)vTaskDelay(1);
    return c;
  }
};
Reply request(const char *method,const String &path,const String &body,JsonDocument &out,const JsonDocument *filter=nullptr) {
  Reply r;
  PatientClient client;
  HTTPClient http;
  http.setConnectTimeout(3000);
  http.setTimeout(8000);
  http.setReuse(false);
  http.useHTTP10(true);  // kein Chunking, damit direkt aus dem Stream gelesen werden kann
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  if(!http.begin(client,base+path)) { r.status=-1;return r; }
  if(body.length())http.addHeader("Content-Type","application/json");
  r.status=http.sendRequest(method,body);
  if(r.status>=200 && r.status<300) {
    if(r.status!=204)r.parsed=!(filter?deserializeJson(out,http.getStream(),DeserializationOption::Filter(*filter)):
                                       deserializeJson(out,http.getStream()));
  } else if(r.status>=400) {
    JsonDocument e;
    if(!deserializeJson(e,http.getStream()))r.error=e["message"]|"";
    r.missingRoute=r.status==405 || (r.status==404 && !r.error.length());
  }
  http.end();
  return r;
}
bool transient(const Reply &r) { return r.status<=0 || r.status>=500; }

String describe(const Reply &r) {
  if(r.status<=0)return tr("Spoolman antwortet nicht","Spoolman not responding");
  if(r.error=="Initial weight is not set.")return tr("Anfangsgewicht fehlt in Spoolman","Initial weight missing in Spoolman");
  if(r.error.length())return ascii(r.error).substring(0,90);
  if(r.status>=200 && r.status<300)return tr("Antwort nicht lesbar","Response not readable");
  return "HTTP "+String(r.status);
}

bool isPlaceholder(const Spool &s) { return isNewName(s.name) && !s.material.length() && !s.maker.length(); }

// Für LCD und Tag-Erkennung aufbereitete Spulen. Nur die zuletzt gefragten: Alle
// gleichzeitig würden bei vielen Spulen den Speicher sprengen.
struct RollSlot { String id;bool known=false;Roll roll; };
RollSlot slots[6];
uint8_t nextSlot=0;
bool buildRoll(const String &id,Roll &r) {
  const Spool *s=spoolForTag(id);
  if(!s)return false;
  const bool fresh=isPlaceholder(*s);
  r.id=id;
  r.material=fresh?String(tr(NEW_DE,NEW_EN)):s->material.length()?ascii(s->material).substring(0,20):String(tr("Unbekannt","Unknown"));
  r.maker=fresh?String():s->maker.length()?ascii(s->maker).substring(0,13):String(tr("Unbekannt","Unknown"));
  r.color=s->color;
  r.weight=r.previous=s->remaining;
  r.spoolWeight=s->tare;
  r.spoolType=String(tr("Nr. ","No. "))+String(s->id);
  r.name=fresh?String(tr("Noch kein Filament","No filament yet")):ascii(s->name);
  return true;
}
// Mit InventoryLock nach jeder Änderung am Bestand aufrufen.
void publish() {
  for(auto &slot:slots) {
    if(!slot.id.length())continue;
    Roll now;
    const bool known=buildRoll(slot.id,now);
    const Roll &old=slot.roll;
    if(known==slot.known && (!known || (now.material==old.material && now.maker==old.maker && now.color==old.color &&
       now.weight==old.weight && now.spoolWeight==old.spoolWeight && now.spoolType==old.spoolType && now.name==old.name)))continue;
    slot.known=known;
    slot.roll=now;
    repaint=true;
  }
}

// --- Flash des ESP32 (128-KB-Partition, unabhängig von der SD-Karte) ---
bool writeFile(const char *path,const JsonDocument &d) {
  if(!storage)return false;
  const String temp=String(path)+".new";
  File f=LittleFS.open(temp,"w");
  const bool ok=f && serializeJson(d,f)==measureJson(d);
  f.close();
  return ok && LittleFS.rename(temp,path);
}
bool readFile(const char *path,JsonDocument &d) {
  if(!storage || !LittleFS.exists(path))return false;
  File f=LittleFS.open(path,"r");
  const bool ok=f && !deserializeJson(d,f);
  f.close();
  return ok && d["url"]==base;  // Daten eines anderen Servers nie verwenden
}
bool savePending() {
  JsonDocument d;
  d["url"]=base;
  JsonArray list=d["items"].to<JsonArray>();
  for(const auto &p:pending) {
    JsonObject o=list.add<JsonObject>();
    o["spool"]=p.spool;o["tag"]=p.tag;o["gross"]=p.gross;o["used"]=p.used;o["problem"]=p.problem;
  }
  const bool ok=writeFile(PENDING_FILE,d);
  if(!ok)debugPrintln("[SPOOLMAN] Zwischenspeicher nicht beschreibbar");
  return ok;
}
void dropPending(int spool) {
  for(auto it=pending.begin();it!=pending.end();++it)if(it->spool==spool) {
    pending.erase(it);
    savePending();
    repaint=true;
    return;
  }
}
// Liefert den Text für die Anzeige. Je Spule zählt nur die neueste Wiegung.
String keepForLater(const Job &j) {
  for(auto it=pending.begin();it!=pending.end();++it)if(it->spool==j.spool) { pending.erase(it);break; }
  pending.push_back({j.spool,j.tag,j.gross,j.used,""});
  repaint=true;
  return savePending()?tr("Gemerkt, wird spaeter gesendet","Kept, will be sent later"):tr("Gemerkt, aber nur bis zum Ausschalten!","Kept, but only until power off!");
}
// Zugeordnete Spulen merken, damit Wiegen auch nach einem Neustart ohne
// Spoolman geht. Gewichtsänderungen höchstens alle fünf Minuten schreiben.
// Spule für Spule statt als ein großes Dokument, das nicht in den Speicher passt.
void writeCache(Print &out,String &tags) {
  JsonDocument head;
  head["url"]=base;
  String text;
  serializeJson(head,text);
  out.print(text.substring(0,text.length()-1)+",\"spools\":[");
  // Alle mit Tag und die neuesten ohne Tag, damit auch ohne NFC-Leser nach
  // einem Neustart offline gewogen werden kann.
  size_t skip=0;
  for(const auto &s:spools)if(!s.tags.size() && !s.fieldTags.size())++skip;
  skip-=min(skip,CACHE_UNTAGGED);
  bool first=true;
  for(const auto &s:spools) {
    if(!s.tags.size() && !s.fieldTags.size() && skip) { --skip;continue; }
    JsonDocument o;
    o["id"]=s.id;o["maker"]=s.maker.str();o["material"]=s.material.str();o["name"]=s.name.str();o["color"]=s.color.str();
    o["remaining"]=s.remaining;o["used"]=s.used;o["tare"]=s.tare;o["r"]=s.hasRemaining;o["t"]=s.hasTare;
    if(s.location.length())o["loc"]=s.location.str();
    if(s.nozzle)o["tn"]=s.nozzle;
    if(s.bed)o["tb"]=s.bed;
    if(s.lastUsed)o["lu"]=s.lastUsed;
    for(const auto &uid:s.tags) { o["tags"].add(uid);tags+=uid+String(s.id)+","; }
    for(const auto &uid:s.fieldTags) { o["fieldTags"].add(uid);tags+=uid+String(s.id)+","; }
    if(!first)out.print(",");
    first=false;
    serializeJson(o,out);
  }
  out.print("]}");
}
struct HashPrint : Print {
  uint32_t hash=2166136261u;
  size_t size=0;
  size_t write(uint8_t c) override { hash=(hash^c)*16777619u;++size;return 1; }
};
// Einzelne Zeichen in den Flash zu schreiben dauert um ein Vielfaches länger.
struct BufferPrint : Print {
  explicit BufferPrint(File &f):file(f) {}
  size_t write(uint8_t c) override { buffer[used++]=c;if(used==sizeof(buffer))send();return 1; }
  void send() { if(used)written+=file.write(buffer,used);used=0; }
  File &file;
  uint8_t buffer[512];
  size_t used=0,written=0;
};
// Im Netzwerk-Task ohne InventoryLock: Das Schreiben dauert bei vielen Spulen
// Sekunden und würde sonst Anzeige und Weboberfläche anhalten. Nur dieser Task
// ändert "spools", darum darf er es hier ohne Sperre lesen.
void saveCache(bool force) {
  static std::atomic<bool> busy{false};
  if(!storage || busy.exchange(true))return;
  struct Release { ~Release() { busy=false; } } release;
  HashPrint sum;
  String tags,ignored;
  writeCache(sum,tags);
  if(sum.hash==cacheHash)return;
  if(!force && tags==cacheTags && cacheAt && millis()-cacheAt<CACHE_MS)return;
  // Auch nach einem Schreibfehler erst bei der nächsten Änderung neu versuchen.
  cacheHash=sum.hash;
  cacheTags=tags;
  cacheAt=millis();
  const String temp=String(CACHE_FILE)+".new";
  File f=LittleFS.open(temp,"w");
  bool ok=false;
  if(f) {
    BufferPrint out(f);
    writeCache(out,ignored);
    out.send();
    // Gezählt statt f.size(): Das stimmt erst, wenn alles im Flash steht.
    ok=out.written==sum.size;
    f.close();
    f=LittleFS.open(temp,"r");
    ok=ok && f && f.size()==sum.size;
  }
  f.close();
  if(!ok || !LittleFS.rename(temp,CACHE_FILE))debugPrintln("[SPOOLMAN] Spulen nicht im Flash gespeichert");
}
void loadCache() {
  {
    JsonDocument head,filter;
    filter["url"]=true;
    if(!LittleFS.exists(CACHE_FILE))return;
    File f=LittleFS.open(CACHE_FILE,"r");
    const bool mine=f && !deserializeJson(head,f,DeserializationOption::Filter(filter)) && head["url"]==base;
    f.close();
    if(!mine)return;  // Daten eines anderen Servers nie verwenden
  }
  File f=LittleFS.open(CACHE_FILE,"r");
  if(!f.find("\"spools\":["))return;
  do {
    JsonDocument o;
    if(deserializeJson(o,f) || usableHeap()<MIN_HEAP)break;
    Spool s;
    s.id=o["id"]|0;s.maker=SharedText(o["maker"]|"");s.material=SharedText(o["material"]|"");s.name=SharedText(o["name"]|"");s.color=SharedText(o["color"]|"#64748b");
    s.remaining=o["remaining"]|0.0F;s.used=o["used"]|0.0F;s.tare=o["tare"]|0.0F;
    s.hasRemaining=o["r"]|false;s.hasTare=o["t"]|false;
    s.location=SharedText(o["loc"]|"");s.nozzle=o["tn"]|0;s.bed=o["tb"]|0;s.lastUsed=o["lu"]|0U;
    for(JsonVariant t:o["tags"].as<JsonArray>())s.tags.push_back(t.as<String>());
    for(JsonVariant t:o["fieldTags"].as<JsonArray>())s.fieldTags.push_back(t.as<String>());
    if(s.id>0 && (spools.empty() || s.id>spools.back().id))spools.push_back(s);
  } while(f.findUntil(",","]"));
}
void loadStorage() {
  storage=LittleFS.begin(true,"/littlefs",5,"spiffs");
  if(!storage) { debugPrintln("[SPOOLMAN] Flash-Speicher nicht verfügbar");return; }
  JsonDocument p;
  if(readFile(PENDING_FILE,p))for(JsonObject o:p["items"].as<JsonArray>())
    pending.push_back({o["spool"]|0,o["tag"]|"",o["gross"]|0.0F,o["used"]|0.0F,o["problem"]|""});
  loadCache();
  cached=!spools.empty();
  publish();
  debugPrintf("[SPOOLMAN] Aus dem Flash: %u Spulen, %u offene Wiegungen\n",unsigned(spools.size()),unsigned(pending.size()));
}

void refresh() {
  JsonDocument filter;
  addSpoolFilter(filter[0].to<JsonObject>());
  // Seitenweise in den Bestand einarbeiten: Eine zweite Liste daneben würde bei
  // vielen Spulen nicht mehr in den Speicher passen. Beide Seiten sind nach
  // Nummer sortiert; was Spoolman nicht mehr nennt, fällt weg.
  bool more=true,full=false;
  size_t fetched=0,at=0;
  String problem;
  while(more && !full && fetched<MAX_SPOOLS) {
    JsonDocument d;
    Reply r;
    // Eine einzelne verlorene Antwort soll die Waage nicht gleich offline melden.
    for(int attempt=0;attempt<2;attempt++) {
      if(attempt)vTaskDelay(pdMS_TO_TICKS(500));
      d.clear();
      r=request("GET","/api/v1/spool?sort=id:asc&limit="+String(PAGE_SIZE)+"&offset="+String(fetched),"",d,&filter);
      if(r.parsed || !(transient(r) || r.status==200))break;
    }
    if(r.status!=200 || !r.parsed || !d.is<JsonArray>()) { problem=describe(r);break; }
    JsonArray page=d.as<JsonArray>();
    more=page.size()==PAGE_SIZE;
    fetched+=page.size();
    InventoryLock guard;
    for(JsonObject o:page) {
      Spool s=parseSpool(o);
      while(at<spools.size() && spools[at].id<s.id)spools.erase(spools.begin()+at);
      if(at<spools.size() && spools[at].id==s.id)spools[at]=s;
      else if(usableHeap()<MIN_HEAP) { full=true;break; }
      else spools.insert(spools.begin()+at,s);
      ++at;
    }
  }
  bool save=false,force=false;
  {
  InventoryLock guard;
  const bool wasReady=ready,wasFailed=failed;
  failed=problem.length()>0;
  if(failed) {
    message=problem;               // letzter bekannter Bestand bleibt sichtbar
    save=force=ready && !wasFailed;
  }
  else {
    if(at<spools.size())spools.resize(at);
    truncated=more || full;
    ready=true;
    message=truncated?String(tr("Verbunden, nur die ersten ","Connected, only the first "))+String(spools.size())+tr(" Spulen geladen"," spools loaded"):
                      String(tr("Verbunden, ","Connected, "))+String(spools.size())+tr(" Spulen"," spools");
    publish();
    save=true;
  }
  if(ready!=wasReady || failed!=wasFailed) {
    repaint=true;
    debugPrintf("[SPOOLMAN] %s\n",message.c_str());
  }
  }
  if(save)saveCache(force);
}

void finishJob(const Job &done,bool ok,const String &text) {
  InventoryLock guard;
  job=Job();
  resultTag=done.tag;
  resultOk=ok;
  resultText=text;
  repaint=true;
  debugPrintf("[SPOOLMAN] %s: %s\n",done.tag.c_str(),text.c_str());
}
bool retryLater(const Job &current) {
  if(current.tries+1>=MAX_TRIES)return false;
  InventoryLock guard;
  job.tries++;
  return true;
}

Reply putMeasure(int spool,float gross,JsonDocument &d) {
  JsonDocument body,filter;
  body["weight"]=roundf(gross*10)/10;
  String text;
  serializeJson(body,text);
  addSpoolFilter(filter.to<JsonObject>());
  // Spoolman erwartet das Bruttogewicht und zieht die Leerspule selbst ab.
  // Ein absoluter Messwert darf nach einem Verbindungsfehler wiederholt werden.
  return request("PUT","/api/v1/spool/"+String(spool)+"/measure",text,d,&filter);
}
// Antwort übernehmen und als Anzeigetext zurückgeben.
String applyMeasure(const Reply &r,JsonDocument &d,const char *prefix,int spool) {
    String info=prefix;
    if(r.parsed) {
      InventoryLock guard;
      Spool updated=parseSpool(d.as<JsonObject>());
      if(Spool *s=spoolById(updated.id)) {
        // Tags nicht aus der Messantwort übernehmen, falls sie dort fehlen.
        s->remaining=updated.remaining;
        s->hasRemaining=updated.hasRemaining;
        s->tare=updated.tare;
        s->hasTare=updated.hasTare;
        s->used=updated.used;
        s->lastUsed=updated.lastUsed;
        publish();
      }
      info+=": "+String(lroundf(updated.remaining))+tr(" g Rest"," g left")+(updated.hasTare?"":tr(" (Leergewicht fehlt!)"," (empty weight missing!)"));
    } else {
      InventoryLock guard;
      refreshNow=true;
    }
    InventoryLock guard;
    dropPending(spool);
    saveCache(true);
    return info;
}
void runWeigh(const Job &j) {
  JsonDocument d;
  const Reply r=putMeasure(j.spool,j.gross,d);
  if(r.status==200)finishJob(j,true,applyMeasure(r,d,tr("Gespeichert","Saved"),j.spool));
  else if(!transient(r))finishJob(j,false,String(tr("Nicht gespeichert: ","Not saved: "))+describe(r));
  else if(!retryLater(j)) {
    String text;
    { InventoryLock guard; text=keepForLater(j);failed=true;message=describe(r); }
    finishJob(j,true,text);
  }
}

// Ergebnis eines nachgesendeten Eintrags; nicht über neuere Meldungen anderer Rollen schreiben.
void reportPending(const Pending &p,bool ok,const String &text) {
  InventoryLock guard;
  if(!ok) {
    for(auto &item:pending)if(item.spool==p.spool && item.gross==p.gross)item.problem=text;
    savePending();
  }
  if(resultTag==p.tag || !resultText.length()) { resultTag=p.tag;resultOk=ok;resultText=(ok?"":tr("Neu wiegen: ","Weigh again: "))+text; }
  repaint=true;
  debugPrintf("[SPOOLMAN] Offene Wiegung Nr. %d: %s\n",p.spool,text.c_str());
}
void sendPending() {
  std::vector<Pending> list;
  { InventoryLock guard; list=pending; }
  for(const auto &p:list) {
    if(p.problem.length())continue;
    JsonDocument filter,current,d;
    addSpoolFilter(filter.to<JsonObject>());
    Reply r=request("GET","/api/v1/spool/"+String(p.spool),"",current,&filter);
    if(r.status==404) { reportPending(p,false,tr("Spule in Spoolman geloescht","Spool deleted in Spoolman"));continue; }
    if(r.status!=200 || !r.parsed)return;   // beim nächsten Abruf erneut
    const Spool now=parseSpool(current.as<JsonObject>());
    if(fabsf(now.used-p.used)>0.06F) {
      // Entweder kam nur die Antwort auf die erste Übertragung nicht an, oder
      // die Spule wurde inzwischen benutzt. Dann wäre der alte Wert falsch.
      if(now.hasRemaining && fabsf(now.remaining-max(0.0F,p.gross-now.tare))<=0.11F)
        reportPending(p,true,applyMeasure(r,current,tr("Gespeichert","Saved"),p.spool));
      else reportPending(p,false,tr("in Spoolman inzwischen geaendert","changed in Spoolman meanwhile"));
      continue;
    }
    r=putMeasure(p.spool,p.gross,d);
    if(r.status==200)reportPending(p,true,applyMeasure(r,d,tr("Nachgesendet","Sent later"),p.spool));
    else if(transient(r))return;
    else reportPending(p,false,describe(r));
  }
}

// Ältere Versionen: UID-Liste im Zusatzfeld ergänzen oder entfernen.
Reply changeField(int spool,const String &uid,bool add) {
  if(add) {
    JsonDocument fields;
    Reply r=request("GET","/api/v1/field/spool","",fields);
    if(r.status!=200 || !r.parsed)return r;
    bool exists=false;
    for(JsonObject f:fields.as<JsonArray>())exists|=f["key"]==FIELD;
    if(!exists) {
      JsonDocument ignored;
      r=request("POST","/api/v1/field/spool/"+String(FIELD),"{\"name\":\"NFC-ID\",\"field_type\":\"text\"}",ignored);
      if(r.status!=200)return r;
    }
  }
  JsonDocument filter,current;
  filter["extra"]=true;
  Reply r=request("GET","/api/v1/spool/"+String(spool),"",current,&filter);
  if(r.status!=200 || !r.parsed)return r;
  String list;
  for(const auto &item:parseField(current["extra"][FIELD]|(const char*)nullptr))
    if(item!=uid)list+=(list.length()?",":"")+item;
  if(add)list+=(list.length()?",":"")+uid;
  // Alte Versionen ersetzen beim PATCH alle Zusatzfelder, neue führen sie
  // zusammen. Deshalb immer alle vorhandenen Werte unverändert mitschicken.
  JsonDocument body;
  body["extra"].to<JsonObject>();
  for(JsonPair p:current["extra"].as<JsonObject>())body["extra"][p.key()]=p.value();
  body["extra"][FIELD]="\""+list+"\"";
  String text;
  serializeJson(body,text);
  JsonDocument ignored;
  return request("PATCH","/api/v1/spool/"+String(spool),text,ignored,&filter);
}

void runLink(const Job &j) {
  const String uid=uidOf(j.tag);
  JsonDocument d;
  Reply r=request("POST","/api/v1/spool/"+String(j.spool)+"/tag","{\"uid\":\""+uid+"\"}",d);
  if(r.missingRoute)r=changeField(j.spool,uid,true);
  if(transient(r) && retryLater(j))return;
  const bool ok=r.status==200 || r.status==201;
  { InventoryLock guard; refreshNow=true; }
  // Erneut melden: Ein gekoppelter Browser öffnet dann gleich die Spule.
  if(ok) { InventoryLock guard; reportedTag=""; }
  if(!ok && j.created)finishJob(j,false,String(tr("Spule Nr. ","Spool no. "))+String(j.spool)+tr(" angelegt, aber ohne Tag"," created, but without tag"));
  else finishJob(j,ok,ok?(j.created?String(tr("Als Spule Nr. ","Created as spool no. "))+String(j.spool)+tr(" angelegt",""):String(tr("Mit Spule Nr. ","Assigned to spool no. "))+String(j.spool)+tr(" verbunden","")):
      r.status==409?String(tr("Tag gehoert in Spoolman schon zu etwas anderem","Tag is already used in Spoolman")):String(tr("Nicht zugeordnet: ","Not assigned: "))+describe(r));
}

// Tag melden. Spoolman bietet ihn dann beim Verknüpfen an und kann die Spule
// im Browser öffnen. Die Antwort nennt eine schon bestehende Zuordnung.
Reply reportScan(const String &tag,JsonDocument &out) {
  JsonDocument body,filter;
  body["uid"]=uidOf(tag);
  body["reader_id"]="filamentwaage-"+String(uint32_t(ESP.getEfuseMac()&0xFFFFFF),HEX);
  body["name"]="Filament-Waage";
  String text;
  serializeJson(body,text);
  filter["matched_spool_id"]=true;
  filter["matched_filament_id"]=true;
  return request("POST","/api/v1/tag/scan",text,out,&filter);
}
void reportNewTag() {
  String tag;
  {
    InventoryLock guard;
    tag=activeId;
    if(!uidOf(tag).length()) { reportedTag="";return; }
    if(tag==reportedTag || !scanSupported || !ready || failed || job.kind!=Kind::None)return;
    reportedTag=tag;
  }
  JsonDocument ignored;
  if(reportScan(tag,ignored).missingRoute)scanSupported=false;
}

// Platzhalter-Filament suchen oder anlegen. Wurde er in Spoolman bearbeitet,
// gehört er zu einer echten Rolle und wird nicht wiederverwendet.
int placeholderFilament(Reply &r) {
  JsonDocument list,filter;
  for(auto k:{"id","name","material"})filter[0][k]=true;
  filter[0]["vendor"]["id"]=true;
  r=request("GET","/api/v1/filament?name=%22Neue%20Rolle%22,%22New%20spool%22&limit=50","",list,&filter);
  if(r.status!=200 || !r.parsed)return 0;
  for(JsonObject f:list.as<JsonArray>())
    if(isNewName(f["name"]|"") && !String(f["material"]|"").length() && f["vendor"].isNull())return f["id"]|0;
  JsonDocument created,only;
  only["id"]=true;
  // Dichte und Durchmesser sind Pflicht, das Gewicht ist für spätere Wiegungen nötig.
  r=request("POST","/api/v1/filament",String("{\"name\":\"")+tr(NEW_DE,NEW_EN)+"\",\"density\":1.24,\"diameter\":1.75,\"weight\":1000,\"comment\":\""+
            tr("Platzhalter der Filament-Waage. Bei der Spule das richtige Filament auswaehlen.",
               "Placeholder of the filament scale. Choose the right filament for the spool.")+"\"}",created,&only);
  return r.parsed?created["id"]|0:0;
}
void runCreate(const Job &j) {
  // Der Bestand auf der Waage kann 30 s alt sein, deshalb direkt nachfragen.
  JsonDocument known;
  Reply r=reportScan(j.tag,known);
  if(transient(r)) { if(!retryLater(j))finishJob(j,false,String(tr("Nicht angelegt: ","Not created: "))+describe(r));return; }
  if(!r.missingRoute) {
    if(r.status!=200 || !r.parsed) { finishJob(j,false,String(tr("Nicht angelegt: ","Not created: "))+describe(r));return; }
    const int spool=known["matched_spool_id"]|0;
    if(spool || (known["matched_filament_id"]|0)) {
      { InventoryLock guard; refreshNow=true; }
      finishJob(j,spool>0,spool?String(tr("Tag gehoert schon zu Spule Nr. ","Tag already belongs to spool no. "))+String(spool):String(tr("Tag haengt in Spoolman an einem Filament","Tag is linked to a filament in Spoolman")));
      return;
    }
  }
  const int filament=placeholderFilament(r);
  if(!filament) {
    if(!transient(r) || !retryLater(j))finishJob(j,false,String(tr("Nicht angelegt: ","Not created: "))+describe(r));
    return;
  }
  JsonDocument created,only;
  only["id"]=true;
  r=request("POST","/api/v1/spool","{\"filament_id\":"+String(filament)+"}",created,&only);
  const int spool=r.parsed?created["id"]|0:0;
  if(!spool) {
    // Nicht wiederholen: Kam nur die Antwort nicht an, gäbe es die Spule doppelt.
    { InventoryLock guard; refreshNow=true; }
    finishJob(j,false,transient(r)?String(tr("Unklar, bitte in Spoolman nachsehen","Unclear, please check in Spoolman")):String(tr("Nicht angelegt: ","Not created: "))+describe(r));
    return;
  }
  InventoryLock guard;
  job.kind=Kind::Link;       // Verbinden mit Wiederholung übernimmt runLink()
  job.spool=spool;
  job.created=true;
  job.tries=0;
}

void runUnlink(const Job &j) {
  const String uid=uidOf(j.tag);
  bool native=false,field=false;
  {
    InventoryLock guard;
    if(Spool *s=spoolById(j.spool)) { native=contains(s->tags,uid);field=contains(s->fieldTags,uid); }
  }
  Reply r;
  r.status=200;
  if(native) { JsonDocument d;r=request("DELETE","/api/v1/spool/"+String(j.spool)+"/tag/"+uid,"",d); }
  if(field && r.status>=200 && r.status<300)r=changeField(j.spool,uid,false);
  if(transient(r) && retryLater(j))return;
  const bool ok=r.status>=200 && r.status<300;
  { InventoryLock guard; refreshNow=true; }
  finishJob(j,ok,ok?String(tr("Zuordnung geloest","Tag removed")):String(tr("Nicht geloest: ","Not removed: "))+describe(r));
}

void worker(void*) {
  uint32_t last=0;
  bool first=true;
  for(;;) {
    Job current;
    bool due;
    {
      InventoryLock guard;
      current=job;
    }
    if(WiFi.status()!=WL_CONNECTED) {
      if(current.kind==Kind::Weigh) {
        String text;
        { InventoryLock guard; text=keepForLater(current); }
        finishJob(current,true,text);
      } else if(current.kind!=Kind::None)finishJob(current,false,tr("Nicht gespeichert: WLAN fehlt","Not saved: no Wi-Fi"));
      InventoryLock guard;
      if(!failed)repaint=true;
      failed=true;
      message=tr("WLAN fehlt","No Wi-Fi");
      first=true;
    } else {
      if(current.kind==Kind::Weigh)runWeigh(current);
      else if(current.kind==Kind::Link)runLink(current);
      else if(current.kind==Kind::Unlink)runUnlink(current);
      else if(current.kind==Kind::Create)runCreate(current);
      reportNewTag();
      {
        InventoryLock guard;
        due=first || refreshNow || millis()-last>=(failed?RETRY_MS:REFRESH_MS);
        refreshNow=false;
      }
      if(due) {
        refresh();
        last=millis();
        first=false;
        bool online;
        { InventoryLock guard; online=!failed && job.kind==Kind::None; }
        if(online)sendPending();
      }
    }
    vTaskDelay(pdMS_TO_TICKS(400));
  }
}

// Leerer Rückgabewert = Auftrag angenommen.
String enqueue(Kind kind,const String &tag,int spool,float gross=0,float used=0) {
  if(job.kind!=Kind::None)return tr("Letzter Vorgang laeuft noch","Still busy, please wait");
  if(!ready && !cached)return tr("Spoolman noch nicht geladen","Spoolman not loaded yet");
  const bool offline=failed || !ready || WiFi.status()!=WL_CONNECTED;
  if(kind==Kind::Weigh && offline) {
    bool replaces=false;
    for(const auto &p:pending)replaces|=p.spool==spool;
    if(!replaces && pending.size()>=MAX_PENDING)return tr("Zu viele offene Wiegungen","Too many pending weighings");
    resultTag=tag;
    resultOk=true;
    resultText=keepForLater({kind,tag,spool,gross,used,0});
    refreshNow=true;
    return "";
  }
  if(offline)return tr("Spoolman nicht erreichbar","Spoolman not reachable");
  job.kind=kind;
  job.tag=tag;
  job.spool=spool;
  job.gross=gross;
  job.used=used;
  job.tries=0;
  job.created=false;
  resultText="";
  repaint=true;
  return "";
}
String weigh(const String &tag,float gross,bool confirmed) {
  Spool *s=spoolForTag(tag);
  if(!s)return tr("Tag ist keiner Spule zugeordnet","Tag is not assigned to a spool");
  if(!scaleCalibrated())return tr("Waage ist noch nicht kalibriert","Scale is not calibrated yet");
  if(isPlaceholder(*s))return tr("Erst Filament in Spoolman waehlen","Choose the filament in Spoolman first");
  // Nie ohne passenden Messwert buchen: 0 g würde die Spule in Spoolman leeren.
  if(!isfinite(gross)) {
    if(activeId!=tag || !sampleFor(tag))return sampleFresh()?tr("Keine aktuelle Messung","No current reading"):tr("Waegezelle misst nicht","Load cell not measuring");
    gross=liveWeight;
  }
  if(gross<MIN_GROSS_G || gross>=SCALE_MAX_WEIGHT_G)return tr("Gewicht ausserhalb des Messbereichs","Weight out of range");
  if(!confirmed && spoolmanLighterThanEmpty(tag,gross))return tr("Leichter als die leere Spule","Lighter than the empty spool");
  return enqueue(Kind::Weigh,tag,s->id,gross,s->used);
}

// "192.168.178.5" -> "http://192.168.178.5:7912"
bool normalizeUrl(String text,String &url) {
  text.trim();
  if(!text.length()) { url="";return true; }
  const bool scheme=text.startsWith("http://");
  if(!scheme && text.indexOf("://")>=0)return false;
  if(scheme)text=text.substring(7);
  while(text.endsWith("/"))text.remove(text.length()-1);
  if(text.endsWith("/api/v1"))text.remove(text.length()-7);
  if(!text.length() || text.length()>110 || text[0]==':' || text[0]=='/')return false;
  for(char c:text)if(!isalnum((unsigned char)c) && !strchr(".-_:/",c))return false;
  if(!scheme && text.indexOf(':')<0 && text.indexOf('/')<0)text+=":7912";
  url="http://"+text;
  return true;
}

void fill(JsonObject o,const Spool &s) {
  o["id"]=s.id;
  o["maker"]=s.maker.str();
  o["material"]=s.material.str();
  o["name"]=s.name.str();
  o["color"]=s.color.str();
  if(s.hasRemaining)o["remaining"]=s.remaining;
  if(s.hasTare)o["tare"]=s.tare;
  JsonArray tags=o["tags"].to<JsonArray>();
  for(const auto &uid:s.tags)tags.add(tagOf(uid));
  for(const auto &uid:s.fieldTags)if(!contains(s.tags,uid))tags.add(tagOf(uid));
}
void sendJson(AsyncWebServerRequest *q,const JsonDocument &d) {
  String text;
  serializeJson(d,text);
  q->send(200,"application/json",text);
}
void answer(AsyncWebServerRequest *q,const String &error) {
  q->send(error.length()?409:202,"text/plain; charset=utf-8",error);
}
}

void spoolmanLoadConfig() {
  base=preferences.getString("spoolman","");
  message=tr("Verbinde ...","Connecting ...");
}
bool spoolmanMode() { return base.length()>0; }
void spoolmanLanguageChanged() {
  // Meldungen und Platzhalternamen entstehen beim nächsten Abruf neu.
  resultText="";
  if(!ready && !failed)message=tr("Verbinde ...","Connecting ...");
  refreshNow=true;
}
bool spoolmanIdle() { return (ready || cached) && job.kind==Kind::None; }
String spoolmanMessage() { return message; }
bool spoolmanTakeRepaint() { bool value=repaint;repaint=false;return value; }
bool spoolmanResultFor(const String &tag,String &text,bool &ok) {
  if(job.kind!=Kind::None && job.tag==tag) { text=tr("Wird an Spoolman gesendet ...","Sending to Spoolman ...");ok=true;return true; }
  if(resultText.length() && resultTag==tag) { text=resultText;ok=resultOk;return true; }
  for(const auto &p:pending)if(p.tag==tag) {
    ok=!p.problem.length();
    text=ok?String(tr("Letzte Wiegung noch nicht gesendet","Last weighing not sent yet")):String(tr("Neu wiegen: ","Weigh again: "))+p.problem;
    return true;
  }
  return false;
}
void spoolmanBeforeRestart() {
  InventoryLock guard;
  if(ready)saveCache(true);
}
size_t spoolmanPending() { return pending.size(); }
String spoolmanManualTag(int spool) {
  if(!spoolById(spool))return "";
  resultText="";
  publish();
  return "NR-"+String(spool);
}
bool spoolmanWeights(const String &tag,SpoolWeights &out) {
  const Spool *s=spoolForTag(tag);
  if(!s)return false;
  out.remaining=s->remaining;out.tare=s->tare;
  out.hasRemaining=s->hasRemaining;out.hasTare=s->hasTare;
  out.placeholder=isPlaceholder(*s);
  return true;
}
bool spoolmanLighterThanEmpty(const String &tag,float gross) {
  const Spool *s=spoolForTag(tag);
  return s && s->hasTare && gross<s->tare-EMPTY_TOLERANCE_G;
}
Roll *spoolmanRoll(const String &id) {
  if(!id.length())return nullptr;
  for(auto &slot:slots)if(slot.id==id)return slot.known?&slot.roll:nullptr;
  RollSlot &slot=slots[nextSlot];
  nextSlot=(nextSlot+1)%6;
  slot.id=id;
  slot.known=buildRoll(id,slot.roll);
  return slot.known?&slot.roll:nullptr;
}
void spoolmanForgetScan() { reportedTag="";resultText=""; }
bool spoolmanDetails(const String &tag,SpoolDetails &out) {
  const Spool *s=spoolForTag(tag);
  if(!s)return false;
  const bool fresh=isPlaceholder(*s);
  out.id=s->id;out.nozzle=s->nozzle;out.bed=s->bed;out.lastUsed=s->lastUsed;
  out.material=fresh?String(tr(NEW_DE,NEW_EN)):ascii(s->material);
  out.name=fresh?String(tr("Noch kein Filament","No filament yet")):ascii(s->name);
  out.maker=ascii(s->maker);out.location=ascii(s->location);out.color=s->color;
  out.remaining=s->remaining;out.tare=s->tare;
  out.hasRemaining=s->hasRemaining;out.hasTare=s->hasTare;
  return true;
}
bool spoolmanOnline() { return ready && !failed; }
size_t spoolmanChoices(std::vector<SpoolChoice> &out,size_t offset,size_t count) {
  // Neueste zuerst; Spulen mit Tag am Ende, weil eine Rolle zwei Tags haben kann.
  std::vector<const Spool*> order;
  for(int linked=0;linked<2;linked++)for(auto it=spools.rbegin();it!=spools.rend();++it)
    if(int(it->tags.size() || it->fieldTags.size())==linked)order.push_back(&*it);
  out.clear();
  for(size_t i=offset;i<order.size() && i<offset+count;i++) {
    const Spool &s=*order[i];
    const bool linked=s.tags.size() || s.fieldTags.size();
    out.push_back({s.id,ascii(String(s.id)+" "+s.material.str()+" "+s.maker.str()),
      ascii(s.name).substring(0,20)+(s.hasRemaining?String(tr("  Rest ","  Left "))+String(lroundf(s.remaining))+" g":String())+(linked?tr("  hat Tag","  has tag"):""),s.color});
  }
  return order.size();
}
void spoolmanLinkFromTouch(const String &tag,int spool) {
  String error=spoolForTag(tag)?String(tr("Tag ist schon zugeordnet","Tag is already assigned")):!spoolById(spool)?String(tr("Spule nicht gefunden","Spool not found")):enqueue(Kind::Link,tag,spool);
  if(!error.length())return;
  resultTag=tag;
  resultOk=false;
  resultText=String(tr("Nicht zugeordnet: ","Not assigned: "))+error;
}
String createSpool(const String &tag) {
  const size_t length=uidOf(tag).length();
  if(length<8 || length>20 || length%2)return tr("Kein gueltiger NFC-Tag","Not a valid NFC tag");
  if(spoolForTag(tag))return tr("Tag ist schon zugeordnet","Tag is already assigned");
  return enqueue(Kind::Create,tag,0);
}
void spoolmanCreateFromTouch(const String &tag) {
  const String error=createSpool(tag);
  if(!error.length())return;
  resultTag=tag;
  resultOk=false;
  resultText=String(tr("Nicht angelegt: ","Not created: "))+error;
}
void spoolmanWeighFromTouch(const String &tag) {
  String error=weigh(tag,NAN,true);  // die Nachfrage kommt schon vorher
  if(!error.length())return;
  resultTag=tag;
  resultOk=false;
  resultText=String(tr("Nicht gewogen: ","Not weighed: "))+error;
}
Startup::Link spoolmanLink() {
  InventoryLock guard;
  return Startup::classify(true,true,false,false,WiFi.status()==WL_CONNECTED && uint32_t(WiFi.localIP())!=0,
                           ready,ready,failed);
}
void beginSpoolman() {
  loadStorage();
  if(xTaskCreatePinnedToCore(worker,"Spoolman",10240,nullptr,1,nullptr,0)!=pdPASS) {
    failed=true;
    message=tr("Zu wenig Speicher","Not enough memory");
  }
}

void spoolmanRoutes() {
  server.on("/api/spoolman/status",HTTP_GET,[](AsyncWebServerRequest *q) {
    InventoryLock guard;
    JsonDocument d;
    d["enabled"]=spoolmanMode();
    d["url"]=base;
    d["ready"]=ready;
    d["failed"]=failed;
    d["message"]=spoolmanMode()?message:String(tr("Nicht eingerichtet","Not set up"));
    d["busy"]=job.kind!=Kind::None;
    d["reader"]=nfcReady;
    d["manual"]=isManualTag(activeId);
    d["loaded"]=autoWeighLoaded() && sampleFresh();
    d["tag"]=activeId;
    d["calibrated"]=scaleCalibrated();
    if(hxHasSample && scaleCalibrated())d["gross"]=liveWeight;
    d["measured"]=scaleCalibrated() && activeId.length() && sampleFor(activeId) && !autoWeighUnloaded();
    d["decimals"]=weightDecimals;
    if(const Spool *s=spoolForTag(activeId))fill(d["spool"].to<JsonObject>(),*s);
    JsonArray open=d["pending"].to<JsonArray>();
    for(const auto &p:pending) {
      JsonObject o=open.add<JsonObject>();
      o["spool"]=p.spool;o["gross"]=p.gross;o["problem"]=p.problem;
    }
    if(resultText.length()) {
      d["result"]["tag"]=resultTag;
      d["result"]["ok"]=resultOk;
      d["result"]["text"]=resultText;
    }
    sendJson(q,d);
  });
  server.on("/api/spoolman/spools",HTTP_GET,[](AsyncWebServerRequest *q) {
    InventoryLock guard;
    const size_t offset=max(0L,q->arg("offset").toInt());
    JsonDocument d;
    d["total"]=spools.size();
    JsonArray list=d["spools"].to<JsonArray>();
    for(size_t i=offset;i<spools.size() && i<offset+25;i++)fill(list.add<JsonObject>(),spools[i]);
    sendJson(q,d);
  });
  server.on("/api/spoolman/config",HTTP_POST,[](AsyncWebServerRequest *q,JsonVariant &body) {
    if(!q->hasHeader("X-Setup")) { q->send(400);return; }
    InventoryLock guard;
    String url;
    if(serverMode()) { q->send(409,"text/plain; charset=utf-8",tr("Erst von Spulenwerk entkoppeln.","Unpair from Spulenwerk first."));return; }
    if(!normalizeUrl(body["url"]|"",url)) {
      q->send(400,"text/plain; charset=utf-8",tr("Adresse ungültig. Beispiel: http://192.168.178.5:7912 (https wird nicht unterstützt)","Invalid address. Example: http://192.168.178.5:7912 (https is not supported)"));
      return;
    }
    if(url!=base && pending.size()) {
      q->send(409,"text/plain; charset=utf-8",tr("Es gibt noch offene Wiegungen für diesen Server. Erst senden lassen oder auf der Startseite verwerfen.","There are pending weighings for this server. Let them be sent or discard them on the start page first."));
      return;
    }
    const bool stored=url.length()?preferences.putString("spoolman",url)==url.length():
                      !preferences.isKey("spoolman") || preferences.remove("spoolman");
    if(!stored) { q->send(500,"text/plain; charset=utf-8",tr("Speichern fehlgeschlagen.","Saving failed."));return; }
    restartAt=millis()+1500;
    q->send(200,"text/plain; charset=utf-8",url);
  });
  server.on("/api/spoolman/weigh",HTTP_POST,[](AsyncWebServerRequest *q) {
    if(!q->hasHeader("X-Setup")) { q->send(400);return; }
    InventoryLock guard;
    // Ohne "gross" zählt nur die aktuelle Messung der aufgelegten Rolle.
    answer(q,weigh(q->arg("tag"),q->hasArg("gross")?q->arg("gross").toFloat():NAN,q->arg("confirm")=="1"));
  });
  server.on("/api/spoolman/discard",HTTP_POST,[](AsyncWebServerRequest *q) {
    if(!q->hasHeader("X-Setup")) { q->send(400);return; }
    InventoryLock guard;
    dropPending(q->arg("spool").toInt());
    q->send(200);
  });
  server.on("/api/spoolman/link",HTTP_POST,[](AsyncWebServerRequest *q) {
    if(!q->hasHeader("X-Setup")) { q->send(400);return; }
    InventoryLock guard;
    const String tag=q->arg("tag");
    const int id=q->arg("spool").toInt();
    const size_t length=uidOf(tag).length();
    if(length<8 || length>20 || length%2) { answer(q,tr("Kein gueltiger NFC-Tag","Not a valid NFC tag"));return; }
    if(spoolForTag(tag)) { answer(q,tr("Tag ist schon zugeordnet. Erst die Zuordnung loesen.","Tag is already assigned. Remove the assignment first."));return; }
    if(!spoolById(id)) { answer(q,tr("Spule nicht gefunden","Spool not found"));return; }
    answer(q,enqueue(Kind::Link,tag,id));
  });
  server.on("/api/spoolman/create",HTTP_POST,[](AsyncWebServerRequest *q) {
    if(!q->hasHeader("X-Setup")) { q->send(400);return; }
    InventoryLock guard;
    answer(q,createSpool(q->arg("tag")));
  });
  server.on("/api/spoolman/choose",HTTP_POST,[](AsyncWebServerRequest *q) {
    if(!q->hasHeader("X-Setup")) { q->send(400);return; }
    InventoryLock guard;
    const int id=q->arg("spool").toInt();
    if(!spoolById(id)) { answer(q,tr("Spule nicht gefunden","Spool not found"));return; }
    if(!autoWeighLoaded() || !sampleFresh() || menuActive()) { answer(q,tr("Erst eine Rolle auflegen","Place a spool first"));return; }
    if(activeId.length() && !isManualTag(activeId)) { answer(q,tr("Es liegt schon eine Rolle mit NFC-Tag auf","A spool with an NFC tag is already on the scale"));return; }
    autoWeighChoose(id);
    answer(q,"");
  });
  server.on("/api/spoolman/unlink",HTTP_POST,[](AsyncWebServerRequest *q) {
    if(!q->hasHeader("X-Setup")) { q->send(400);return; }
    InventoryLock guard;
    const String tag=q->arg("tag");
    const Spool *s=spoolForTag(tag);
    if(!s || isManualTag(tag)) { answer(q,tr("Tag ist keiner Spule zugeordnet","Tag is not assigned to a spool"));return; }
    answer(q,enqueue(Kind::Unlink,tag,s->id));
  });
}

void spoolmanPages() {
  server.on("/",HTTP_GET,[](AsyncWebServerRequest *q) {
    if(wifiSetupMode)q->redirect("/setup");
    else sendPage(q,{SPOOLMAN_DASHBOARD});
  });
  server.on("/spools",HTTP_GET,[](AsyncWebServerRequest *q) { q->redirect("/"); });
}
