#include "App.h"

#include "web/WebPages.h"
#include "Spoolman.h"
#include "DisplayMenu.h"
#include "Charging.h"
extern const char SETTINGS_SPOOLMAN[];
extern const char SPOOLMAN_HINT[];
extern const char CALIBRATE_HINT[];
extern const char SETTINGS_LANGUAGE[];

const char INVENTORY_STATUS[] PROGMEM=R"HTML(
<script>
(()=>{
  const section=document.createElement('section');
  section.style.cssText='max-width:1000px;margin:12px auto;padding:12px;background:white;border-radius:10px;border:1px solid #cbd5e1';
  const status=document.createElement('strong');
  status.setAttribute('role','status');
  section.append(status);
  const reader=document.createElement('div'), resolve=document.createElement('button');
  resolve.hidden=true;
  resolve.style.display='none';
  resolve.textContent='Offene Änderung sichern und Spulenwerk-Stand laden';
  resolve.onclick=async()=>{
    if(!confirm('Serverbestand übernehmen? Die alte Änderung wird auf SD archiviert, nicht übertragen. Neue vorgemerkte NFC-IDs werden anschließend ergänzt. Vorher die Rolle abnehmen.'))return;
    resolve.disabled=true;
    try{
      const r=await fetch('/api/inventory/resolve',{method:'POST',headers:{'X-Setup':'1'}});
      if(!r.ok)throw Error(await r.text()||'Übernahme fehlgeschlagen');
    }catch(e){alert(e.message);resolve.disabled=false}
  };
  section.append(reader,resolve);
  const tools=document.querySelector('#tools');
  let showLink=()=>{};
  if(tools){
    tools.before(section);
    section.className='card';
    const heading=document.createElement('h2');
    heading.textContent='Filamentverwaltung';
    section.prepend(heading);
    const note=document.createElement('p'), button=document.createElement('button');
    section.append(note,button);
    button.disabled=true;
    let busy=false, waiting=false, restart=false;
    showLink=state=>{
      if(waiting || busy)return;
      button.style.display=state.spoolman?'none':'';
      if(state.spoolman){note.textContent='Rollen werden in Spoolman verwaltet. Für Spulenwerk zuerst die Spoolman-Adresse entfernen.';return}
      if(state.restarting && state.unlinking && !restart){
        restart=true;
        note.textContent='Entkoppelt. Die Waage startet im lokalen Betrieb neu.';
        setTimeout(()=>location.reload(),22000);
      }
      button.disabled=restart || state.unlinking || state.restarting;
      const unlink=state.paired, local=unlink && state.fallback;
      button.textContent=local?'Nur auf der Waage entkoppeln':unlink?'Von Spulenwerk entkoppeln':'Mit Spulenwerk koppeln';
      if(!restart)note.textContent=local?'Serverzugang in Spulenwerk unter Geräte separat prüfen und bei Bedarf entziehen.':
        unlink?'Beim Entkoppeln bleibt der letzte synchronisierte Bestand auf der SD-Karte erhalten.':
        'Starte das Pairing auch in Spulenwerk unter Geräte. Beide Seiten haben fünf Minuten Zeit.';
      button.onclick=async()=>{
        if(unlink && !confirm(local?'Lokalen Schlüssel entfernen? Der Serverzugang kann weiterhin bestehen.':
          'Zugang in Spulenwerk entziehen und mit dem letzten SD-Bestand lokal weiterarbeiten?'))return;
        busy=true;
        button.disabled=true;
        try{
          const path=unlink?'unpair'+(local?'?local=1':''):'pair';
          const r=await fetch('/api/inventory/'+path,{method:'POST',headers:{'X-Setup':'1'}});
          if(!r.ok)throw Error(await r.text()||'Vorgang fehlgeschlagen');
          waiting=!unlink;
          note.textContent=unlink?'Entkopplung läuft …':'Pairing gestartet. In Spulenwerk den Fingerabdruck mit dem LCD vergleichen und die PIN bestätigen. Nach dem Neustart Seite neu laden.';
        }catch(e){alert(e.message);button.disabled=false}
        finally{busy=false}
      };
    };
    const timer=document.createElement('div');
    timer.innerHTML='<h3>Display</h3><label>Beleuchtung nach Minuten ausschalten<input type="number" min="0" max="1440" step="1" required disabled></label><p>0 = dauerhaft an. Die erste Berührung weckt nur das Display.</p><button disabled>Anzeigezeit speichern</button><output></output>';
    tools.append(timer);
    const input=timer.querySelector('input'), save=timer.querySelector('button'), result=timer.querySelector('output');
    fetch('/api/display').then(r=>r.json()).then(v=>{input.value=v.minutes;input.disabled=save.disabled=false});
    save.onclick=async()=>{
      if(!input.reportValidity())return;
      const r=await fetch('/api/display?minutes='+input.valueAsNumber,{method:'POST',headers:{'X-Setup':'1'}});
      result.textContent=r.ok?'Gespeichert':'Speichern fehlgeschlagen';
    };
  }else (document.querySelector('header')||document.querySelector('h1')).after(section);
  async function update(){
    try {
      const state=await (await fetch('/api/inventory/status',{cache:'no-store'})).json();
      showLink(state);
      reader.textContent=(state.reader?'PN532 bereit':'PN532 nicht bereit')+
        (state.tag?' · NFC: '+state.tag:'')+(state.queued?' · Neue Rollen auf SD: '+state.queued:'')+
        (state.queueError?' · NFC-Sicherung fehlgeschlagen, SD prüfen':'')+
        (state.backup?' · SD-Sicherung: '+state.backup:'');
      resolve.hidden=!state.conflict;
      resolve.style.display=state.conflict?'block':'none';
      resolve.disabled=!!state.restoring;
      if(state.paired && !tools){
        const form=document.querySelector('#spoolForm') || (location.pathname==='/spools' && document.querySelector('#f'));
        if(form){
          form.hidden=true;
          form.previousElementSibling.textContent='Spulentypen werden zentral in Spulenwerk verwaltet.';
          document.querySelectorAll('#spoolList button, #list button').forEach(b=>b.hidden=true);
        }
      }
      status.textContent='Filamentverwaltung · '+state.mode+' · '+state.status+(state.writable?'':' · Bearbeitung gesperrt');
      status.style.color=state.writable?'#075985':'#a34108';
    }catch{status.textContent='Speicherstatus nicht erreichbar';}
    setTimeout(update,3000);
  }
  update();
  const original=window.fetch;
  window.fetch=async (url,options)=>{
    const response=await original(url,options);
    if(typeof url==='string' && /^\/api\/(roll|spools|weigh)\b/.test(url) && ['POST','DELETE'].includes(options?.method)){
      if(!response.ok){alert('Speichern fehlgeschlagen. Bitte Speicherstatus prüfen.');throw Error('Speicherfehler');}
      if(response.status===202)status.textContent='Server · Übertragung ausstehend';
    }
    return response;
  };
})();
</script>)HTML";

// Sendet die Teile einer Seite nacheinander direkt aus dem Flash. Ein
// AsyncResponseStream bräuchte die ganze Seite am Stück im RAM und schneidet sie
// ohne Fehlermeldung ab, wenn kein so großer Block mehr frei ist.
void sendPage(AsyncWebServerRequest *q,std::vector<const char*> parts) {
  size_t part=0,offset=0;
  q->send(q->beginChunkedResponse("text/html; charset=utf-8",[parts,part,offset](uint8_t *out,size_t size,size_t) mutable -> size_t {
    size_t filled=0;
    while(filled<size && part<parts.size()) {
      const size_t length=strnlen(parts[part]+offset,size-filled);
      memcpy(out+filled,parts[part]+offset,length);
      filled+=length;
      offset+=length;
      if(!parts[part][offset]) { ++part;offset=0; }
    }
    return filled;
  }));
}

// Aktueller Zustand für die AJAX-Statusanzeige im WebUI.
String statusJson()  {
  Roll*r=findRoll(activeId);
  float shownWeight=fabsf(liveWeight)<(weightDecimals?0.05F:0.5F)?0.0F:liveWeight;
  String weight=hxHasSample?String(shownWeight,static_cast<unsigned int>(weightDecimals)):String(0.0F,static_cast<unsigned int>(weightDecimals));
  weight.replace(".",",");
  String s="{\"weight\":\""+weight+"\",\"id\":\""+esc(activeId)+"\",\"material\":\""+esc(r?r->material:"")+"\",\"maker\":\""+esc(r?r->maker:"")+"\",\"time\":\""+clockText()+"\",\"internet\":"+(internetAvailable?"true":"false")+",\"battery\":"+String(batteryPercent())+",\"power\":"+String(unsigned(powerState()))+",\"voltage\":"+String(batteryVoltage(),2)+",\"ip\":\""+(WiFi.status()==WL_CONNECTED?WiFi.localIP().toString():WiFi.softAPIP().toString())+"\"}";
  return s;
}
void web()  {
  server.on("/api/display",HTTP_GET,[](AsyncWebServerRequest*q){
    q->send(200,"application/json",String("{\"minutes\":")+String(displayMinutes.load())+"}");
  });
  server.on("/api/display",HTTP_POST,[](AsyncWebServerRequest*q){
    String v=q->arg("minutes");
    if(!q->hasHeader("X-Setup") || !v.length() || v.length()>4 ||
       strspn(v.c_str(),"0123456789")!=v.length() || v.toInt()>1440){q->send(400);return;}
    if(!preferences.putUInt("lcdMinutes",v.toInt())){q->send(500);return;}
    displayMinutes=v.toInt();
    q->send(200);
  });
  inventoryRoutes();
  spoolmanRoutes();
  languageRoutes();
#ifdef SPOOLMAN_TEST
  testRoutes();
#endif
  if(spoolmanMode())spoolmanPages();  // zuerst registriert, ersetzt "/" und "/spools"
  server.on("/",HTTP_GET,[](AsyncWebServerRequest*q) {
    if(wifiSetupMode) {
      languageFromBrowser(q);
      q->send(200,"text/html; charset=utf-8",WIFI_SETUP);
      return;
    }
    std::vector<const char*> parts;
    parts.push_back(DASHBOARD3);
    parts.push_back(COLOR_STYLE);
    parts.push_back(WEB_ACTIONS);
    parts.push_back(WEB_CUSTOM_OPTIONS);
    parts.push_back(WEB_EDIT_PRESERVE);
    parts.push_back(WEB_LOCK_EDIT_DROPDOWNS);
    parts.push_back(WEB_ACTIVE_HIGHLIGHT);
    parts.push_back(WEB_SPOOL_WEIGHT);
    parts.push_back(WEB_SPOOL_TYPES);
    parts.push_back(WEB_SPOOL_NAV);
    parts.push_back(WEB_WEIGHT_FORMAT);
    if(!scaleCalibrated())parts.push_back(CALIBRATE_HINT);
    if(!serverMode())parts.push_back(SPOOLMAN_HINT);
    parts.push_back(INVENTORY_STATUS);
    sendPage(q,parts);
  });
  server.on("/spools",HTTP_GET,[](AsyncWebServerRequest*q) {
    std::vector<const char*> parts;
    parts.push_back(SPOOLS_PAGE);
    parts.push_back(INVENTORY_STATUS);
    sendPage(q,parts);
  });
  server.on("/setup",HTTP_GET,[](AsyncWebServerRequest*q) {
    if(wifiSetupMode)languageFromBrowser(q);
    q->send(200,"text/html; charset=utf-8",WIFI_SETUP);
  });
  server.on("/settings",HTTP_GET,[](AsyncWebServerRequest*q) {
    static const String version=String("<script>const FW_VERSION='")+FIRMWARE_VERSION+"',UPDATE_URL='"+UPDATE_URL+"';</script>";
    static const String footer=String("<p>Firmware-Version: ")+FIRMWARE_VERSION+"</p>";
    std::vector<const char*> parts;
    parts.push_back(SETTINGS);
    parts.push_back(SETTINGS_EXT);
    parts.push_back(SETTINGS_SPOOLMAN);
    parts.push_back(SETTINGS_LANGUAGE);
    parts.push_back(SETTINGS_SYNC);
    parts.push_back(SETTINGS_NET);
    parts.push_back(SETTINGS_NTP_VALUE);
    if(serverMode())parts.push_back("<script>document.querySelector('#ntp').previousElementSibling.textContent='Diese Waage ist gekoppelt und bekommt die Uhrzeit von Spulenwerk.'</script>");
    parts.push_back(SETTINGS_TOUCH);
    parts.push_back(SETTINGS_WEIGHT_FORMAT);
    parts.push_back("<script type=\"application/json\" id=\"rgbLedTexts\">");
    parts.push_back(tr(LangDE::LED_UI_JSON,LangEN::LED_UI_JSON));
    parts.push_back("</script>");
    parts.push_back(SETTINGS_LED);
    parts.push_back(version.c_str());
    parts.push_back(SETTINGS_UPDATE);
    parts.push_back(SETTINGS_HX711);
    parts.push_back(INVENTORY_STATUS);
    parts.push_back(footer.c_str());
    sendPage(q,parts);
  });
  server.on("/api/status",HTTP_GET,[](AsyncWebServerRequest*q) {
    InventoryLock inventory;
    q->send(200,"application/json",statusJson());
  });
  server.on("/api/wifi/networks",HTTP_GET,[](AsyncWebServerRequest*q) {
    q->send(200,"application/json",scannedNetworks());
  });
  server.on("/api/wifi/connect",HTTP_POST,[](AsyncWebServerRequest*q, JsonVariant &body) {
    JsonObject j=body.as<JsonObject>();
    String ssid=j["ssid"]|"",pass=j["password"]|"";
    if(!ssid.length()||!pass.length()) {
      q->send(400);
      return;
    }
    languageSet(english.load());  // bei der Einrichtung erkannte Sprache behalten
    preferences.putString("ssid",ssid);
    preferences.putString("pass",pass);
    debugPrintf("[WLAN] Zugang fuer %s gespeichert; Neustart\n",ssid.c_str());
    restartAt=millis()+1500;
    q->send(200,"application/json","{\"ok\":true}");
  });
  server.on("/api/settings/network",HTTP_POST,[](AsyncWebServerRequest*q, JsonVariant &body) {
    JsonObject j=body.as<JsonObject>();
    String ssid=j["ssid"]|"",pass=j["password"]|"";
    if(!ssid.length()) {
      q->send(400);
      return;
    }
    preferences.putString("ssid",ssid);
    if(pass.length())preferences.putString("pass",pass);
    bool dhcp=j["dhcp"]|true;
    preferences.putBool("dhcp",dhcp);
    preferences.putString("ip",j["ip"]|"");
    preferences.putString("gw",j["gw"]|"");
    preferences.putString("mask",j["mask"]|"");
    debugPrintf("[WLAN] Einstellungen fuer %s gespeichert; DHCP: %s\n",ssid.c_str(),dhcp?"an":"aus");
    restartAt=millis()+1500;
    q->send(200,"application/json","{\"ok\":true}");
  });
  server.on("/api/rolls",HTTP_GET,[](AsyncWebServerRequest*q) {
    InventoryLock inventory;
    q->send(200,"application/json",rollsJson());
  });
  server.on("/api/options",HTTP_GET,[](AsyncWebServerRequest*q) {
    InventoryLock inventory;
    q->send(200,"application/json",String("{\"makers\":")+jsonValues(customMakers)+",\"materials\":"+jsonValues(customMaterials)+"}");
  });
  server.on("/api/spools",HTTP_GET,[](AsyncWebServerRequest*q) {
    InventoryLock inventory;
     q->send(200,"application/json",spoolsJson()); });
  server.on("/api/spools",HTTP_POST,[](AsyncWebServerRequest*q,JsonVariant &body) {
    InventoryLock inventory;
    if(serverMode()){q->send(409,"text/plain","Spulentypen in Spulenwerk bearbeiten.");return;}
    if(spoolmanMode()){q->send(409,"text/plain","Bitte in Spoolman bearbeiten.");return;}
    if(!inventoryWritable()) { q->send(503,"application/json","{\"error\":\"Bestand gesperrt\"}"); return; }
    JsonObject data=body.as<JsonObject>();String name=data["name"]|"";name.trim();float weight=max(0.0F,data["weight"]|0.0F);
    if(!name.length()){q->send(400);return;}bool found=false;
    for(SpoolType &type:spoolTypes)if(type.name.equalsIgnoreCase(name)){type.name=name;type.weight=weight;found=true;break;}
    if(!found)spoolTypes.push_back({name,weight});saveSpoolTypes();q->send(inventoryResult(),"application/json","{\"ok\":true}");
  });
  server.on("/api/spools",HTTP_DELETE,[](AsyncWebServerRequest*q) {
    InventoryLock inventory;
    if(serverMode()){q->send(409,"text/plain","Spulentypen in Spulenwerk bearbeiten.");return;}
    if(spoolmanMode()){q->send(409,"text/plain","Bitte in Spoolman bearbeiten.");return;}
    if(!inventoryWritable()) { q->send(503,"application/json","{\"error\":\"Bestand gesperrt\"}"); return; }
     String name=q->arg("name");for(auto it=spoolTypes.begin();it!=spoolTypes.end();++it)if(it->name==name){spoolTypes.erase(it);break;}if(spoolTypes.empty())spoolTypes.push_back({"Standard",0});saveSpoolTypes();q->send(inventoryResult()); });
  server.on("/api/roll",HTTP_POST,[](AsyncWebServerRequest*q, JsonVariant &body) {
    InventoryLock inventory;
    if(spoolmanMode()){q->send(409,"text/plain","Bitte in Spoolman bearbeiten.");return;}
    if(!inventoryWritable()) { q->send(503,"application/json","{\"error\":\"Bestand gesperrt\"}"); return; }
    JsonObject j=body.as<JsonObject>();
    String id=j["id"]|"";
    // Rollen entstehen ausschließlich durch eine erkannte NFC-ID.
    // Das WebUI darf anschließend nur bestehende Rollen bearbeiten.
    if(!id.length()) {
      q->send(400,"application/json","{\"error\":\"NFC-ID erforderlich\"}");
      return;
    }
    Roll*r=findRoll(id);
    if(!r) {
      rolls.push_back( {
        id
      });
      r=&rolls.back();
    }
    r->material=j["material"]|"";
    r->maker=j["maker"]|"";
    r->color=j["color"]|"#3b82f6";
    if(j["spoolWeight"].is<float>())r->spoolWeight=max(0.0F,j["spoolWeight"].as<float>());
    if(j["spoolType"].is<const char*>())r->spoolType=j["spoolType"].as<String>();
    rememberCustomValue("makers",customMakers,r->maker);
    rememberCustomValue("materials",customMaterials,r->material);
    saveDb();
    q->send(inventoryResult(),"application/json",String("{\"id\":\"")+id+"\"}");
  });
  server.on("/api/roll",HTTP_DELETE,[](AsyncWebServerRequest*q) {
    InventoryLock inventory;
    if(spoolmanMode()){q->send(409,"text/plain","Bitte in Spoolman bearbeiten.");return;}
    if(!inventoryWritable()) { q->send(503,"application/json","{\"error\":\"Bestand gesperrt\"}"); return; }
    String id=q->arg("id");
    for(auto it=rolls.begin();
    it!=rolls.end();
    ++it)if(it->id==id) {
      rolls.erase(it);
      saveDb();
      break;
    }
    q->send(inventoryResult());
  });
  server.on("/api/weigh",HTTP_POST,[](AsyncWebServerRequest*q) {
    InventoryLock inventory;
    if(spoolmanMode()){q->send(409,"text/plain","Bitte in Spoolman bearbeiten.");return;}
    if(!inventoryWritable()) { q->send(503,"application/json","{\"error\":\"Bestand gesperrt\"}"); return; }
    if(!scaleCalibrated() && !q->hasArg("weight")) { q->send(409,"text/plain; charset=utf-8","Waage ist noch nicht kalibriert.");return; }
    String id=q->arg("id");
    if(Roll*r=findRoll(id)) {
      r->previous=r->weight;
      r->weight=max(0.0F,q->hasArg("weight")?q->arg("weight").toFloat():liveWeight-r->spoolWeight);
      saveDb();
      bool written=inventoryResult()!=507 && writeTag(*r);
      debugPrintf("[NFC] Daten nach Web-Wiegen schreiben: %s\n",written?"OK":"FEHLER");
    }
    q->send(inventoryResult());
  });
  server.on("/api/nfc/read",HTTP_POST,[](AsyncWebServerRequest*q) {
    InventoryLock inventory;
    // Keine zusätzliche NFC-Abfrage aus dem Web-Task: Sie würde die 500-ms-
    // Ruhephase unterbrechen. Die zyklische Erkennung aktualisiert die Auswahl.
    String id;
    {
      SensorLock lock(pdMS_TO_TICKS(1000));
      if(!lock) {
        q->send(503,"application/json","{\"id\":\"\",\"error\":\"Sensoren belegt, bitte erneut versuchen\"}");
        return;
      }
      if(scanCompleted && uint32_t(millis()-lastScanFinishedAt)<=3*NFC_READ_INTERVAL_MS)
        id=lastScannedId;
    }
    q->send(200,"application/json",String("{\"id\":\"")+esc(id)+"\",\"exists\":"+(findRoll(id)?"true":"false")+"}");
  });
  server.on("/api/touch/calibrate",HTTP_POST,[](AsyncWebServerRequest*q) {
    InventoryLock inventory;
    touchCalStep=0;
    debugPrintln("[TOUCH] Kalibrierung gestartet");
    draw();
    q->send(200,"application/json","{\"ok\":true}");
  });
  server.on("/api/settings/ntp",HTTP_POST,[](AsyncWebServerRequest*q,JsonVariant &body) {
    String ntp=body.as<JsonObject>()["server"]|"de.pool.ntp.org";
    ntp.trim();
    if(!ntp.length())ntp="de.pool.ntp.org";
    preferences.putString("ntp",ntp);
    ntpConfigured=false;
    restartAt=0;
    configureNtp(true);
    q->send(200,"application/json","{\"ok\":true}");
  });
  server.on("/api/settings/ntp",HTTP_GET,[](AsyncWebServerRequest*q) {
    String ntp=preferences.getString("ntp","de.pool.ntp.org");
    q->send(200,"application/json",String("{\"server\":\"")+esc(ntp)+"\",\"time\":\""+clockText()+"\",\"syncs\":"+ntpSyncs.load()+"}");
  });
  server.on("/api/settings/ntp/sync",HTTP_POST,[](AsyncWebServerRequest*q) {
    if(serverMode()){
      requestServerTime();
      q->send(202,"application/json","{\"pending\":true}");
      return;
    }
    // Nur anstoßen: Die Seite fragt nach, bis der Zähler steigt. Warten würde den Webserver blockieren.
    const uint32_t before=ntpSyncs.load();
    configureNtp(true);
    q->send(200,"application/json",String("{\"syncs\":")+before+"}");
  });
  server.on("/api/settings/hx711",HTTP_GET,[](AsyncWebServerRequest*q) {
    q->send(200,"application/json",String("{\"factor\":")+String(hxCalibration,2)+"}");
  });
  server.on("/api/settings/hx711",HTTP_POST,[](AsyncWebServerRequest*q,JsonVariant &body) {
    float factor=body.as<JsonObject>()["factor"]|0.0F;
    if(fabsf(factor)<1.0F || fabsf(factor)>1000000.0F) {
      q->send(400,"application/json","{\"ok\":false}");
      return;
    }
    hxCalibration=factor;
    preferences.putFloat("hxcal",hxCalibration);
    requestedHxCalibration.store(hxCalibration);
    debugPrintf("[HX711] Kalibrierwert via WebUI gesetzt: %.2f\n",hxCalibration);
    q->send(200,"application/json","{\"ok\":true}");
  });
  server.on("/api/settings/weight-format",HTTP_GET,[](AsyncWebServerRequest*q) {
    q->send(200,"application/json",String("{\"decimals\":")+String(weightDecimals)+"}");
  });
  server.on("/api/settings/weight-format",HTTP_POST,[](AsyncWebServerRequest*q,JsonVariant &body) {
    int decimals=body.as<JsonObject>()["decimals"]|1;
    if(decimals!=0 && decimals!=1) {
      q->send(400,"application/json","{\"ok\":false}");
      return;
    }
    weightDecimals=decimals;
    preferences.putUChar("wdec",weightDecimals);
    q->send(200,"application/json","{\"ok\":true}");
  });
  server.on("/api/settings/led",HTTP_GET,[](AsyncWebServerRequest*q) {
    SensorLock lock(pdMS_TO_TICKS(1000));
    if(!lock) { q->send(503,"application/json","{\"error\":\"sensor busy\"}");return; }
    q->send(200,"application/json",ledSettingsJson());
  });
  server.on("/api/settings/led",HTTP_POST,[](AsyncWebServerRequest*q,JsonVariant &body) {
    handleLedSettings(q,body);
  });
  static bool otaOk=false;
  server.on("/api/ota",HTTP_POST,[](AsyncWebServerRequest*q) {
    const bool ok=otaOk;
    otaOk=false;
    q->send(ok?200:500,"application/json",ok?"{\"ok\":true}":"{\"ok\":false}");
    if(ok)restartAt=millis()+10000;
  },[](AsyncWebServerRequest*q,String,size_t index,uint8_t *data,size_t len,bool final) {
    if(!index) {
      debugPrintln("[OTA] Update gestartet");
      otaOk=false;
      // Ein abgebrochener Upload würde jeden weiteren bis zum Neustart blockieren.
      if(Update.isRunning())Update.abort();
      // Der Update-Knopf schickt die Prüfsumme mit, der Upload von Hand nicht.
      if(Update.begin(UPDATE_SIZE_UNKNOWN) && q->hasParam("md5") && !Update.setMD5(q->getParam("md5")->value().c_str()))Update.abort();
    }
    if(!Update.hasError())Update.write(data,len);
    if(final) {
      otaOk=!Update.hasError() && Update.end(true);
      if(otaOk)debugPrintln("[OTA] Update OK");
      else debugPrintf("[OTA] Fehler: %u\n",Update.getError());
    }
  });
  server.onNotFound([](AsyncWebServerRequest*q) {
    if(wifiSetupMode)q->redirect("/setup");
    else q->send(404,"text/plain","Nicht gefunden");
  });
  server.begin();
}
