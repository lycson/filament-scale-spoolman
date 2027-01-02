#include "App.h"
#include "Charging.h"
#include "DisplayMenu.h"
#include "Spoolman.h"
#include "AutoWeigh.h"
#ifdef SPOOLMAN_TEST
#include "Startup.h"
static bool testHold=false,testStart=false;
#endif

namespace {
enum class Page : uint8_t { None, Main, Calibrate, Spools, Info, Details };
Page page=Page::None;
uint32_t restartAsked=0, infoDrawn=0;

// --- Beleuchtung ---
constexpr uint8_t LEVELS[]={100,75,50,25,10};
uint8_t percent=0;
bool pwm=false,lit=false;
uint8_t brightness() {
  if(!percent)percent=constrain(int(preferences.getUChar("lcdBright",100)),10,100);
  return percent;
}
void applyBacklight() {
  if(!pwm)pwm=ledcAttach(PIN_TFT_BL,5000,8);
  if(pwm)ledcWrite(PIN_TFT_BL,lit?brightness()*255/100:0);
  else digitalWrite(PIN_TFT_BL,lit?HIGH:LOW);
}

void title(const String &text) {
  screen.fillScreen(C_BG);
  screen.fillRect(0,0,320,36,C_HEADER);
  screen.setTextColor(C_TEXT);
  screen.setTextSize(2);
  screen.setCursor(10,10);
  screen.print(text);
}
void line(const String &text,int y,uint16_t color=C_TEXT,int size=2) {
  screen.setTextSize(size);
  screen.setTextColor(color);
  screen.setCursor(14,y);
  screen.print(text.substring(0,size==2?25:50));
}

// --- Hauptseite ---
constexpr int ROWS=11,ROW_TOP=42,ROW_STEP=39,ROW_HEIGHT=35;
void row(int i,const String &name,const String &value="",uint16_t color=C_PANEL) {
  const int y=ROW_TOP+i*ROW_STEP;
  screen.fillRoundRect(8,y,304,ROW_HEIGHT,8,color);
  screen.setTextColor(C_TEXT);
  screen.setTextSize(2);
  screen.setCursor(18,y+10);
  screen.print(name);
  screen.setCursor(302-int(value.length())*12,y+10);
  screen.print(value);
}
void drawMain() {
  const unsigned minutes=displayMinutes.load();
  title(tr("Einstellungen","Settings"));
  row(0,tr("Waage kalibrieren","Calibrate scale"),">");
  row(1,tr("Auto-Wiegen","Auto weigh"),!spoolmanMode()?"-":autoWeighEnabled()?tr("an","on"):tr("aus","off"));
  row(2,tr("Helligkeit","Brightness"),String(brightness())+" %");
  row(3,tr("Display aus","Display off"),minutes?String(minutes)+" min":String(tr("nie","never")));
  row(4,"Status-LED",rgbEnabled.load()?tr("an","on"):tr("aus","off"));
  row(5,tr("Anzeige","Resolution"),weightDecimals?tr("0,1 g","0.1 g"):"1 g");
  row(6,tr("Touch kalibrieren","Calibrate touch"),">");
  row(7,"Sprache/Language",tr("Deutsch","English"));
  row(8,"Info",">");
  row(9,restartAsked?tr("Wirklich neu starten?","Really restart?"):tr("Neustart","Restart"),"",restartAsked?C_RED:C_PANEL);
  row(10,tr("Zurueck","Back"),"",C_BLUE);
}
void toggleLed() {
  SensorLock lock(pdMS_TO_TICKS(200));
  if(!lock)return;
  JsonDocument led;
  if(deserializeJson(led,ledSettingsJson()))return;
  led["enabled"]=!rgbEnabled.load();
  String json;
  serializeJson(led,json);
  if(preferences.putString("ledcfg",json)==json.length())loadLedSettings();
}

// --- Kalibrieren: leer tarieren, bekanntes Gewicht auflegen, Faktor berechnen ---
enum class Step : uint8_t { Empty, Taring, Weight, Done };
Step step=Step::Empty;
int reference=500;
uint32_t stepAt=0,sampleSeen=0;
float rawNow=0,rawBefore=0;
bool stable=false;
String calMessage;
constexpr int DELTAS[]={-100,-10,-1,1,10,100};
constexpr float MIN_RAW=1000.0F;  // Rauschen ohne aufgelegtes Gewicht ausschließen

void go(Step next) { step=next;stepAt=millis();sampleSeen=sampleCount();stable=false;rawBefore=rawNow=0;menuDraw(); }
void drawReference() {
  screen.fillRect(14,150,292,30,C_BG);
  screen.setTextSize(3);
  screen.setTextColor(C_TEXT);
  screen.setCursor(14,152);
  screen.print(String(reference)+" g");
}
void drawMeasured() {
  screen.fillRect(14,268,292,46,C_BG);
  if(!sampleFresh())line(tr("Keine Messwerte","No readings"),272,C_ORANGE);
  else if(fabsf(lastRawNet)<MIN_RAW)line(tr("Kein Gewicht erkannt","No weight detected"),272,C_MUTED);
  else line(stable?tr("Messwert ruhig","Reading is steady"):tr("Messwert schwankt ...","Reading is moving ..."),272,stable?C_GREEN:C_ORANGE);
  if(calMessage.length())line(calMessage,298,C_ORANGE,1);
}
void drawCalibrate() {
  title(tr("Waage kalibrieren","Calibrate scale"));
  if(step==Step::Empty) {
    line(tr("1. Alles von der","1. Take everything"),70);line(tr("   Waage nehmen.","   off the scale."),94);
    line(tr("2. Auf Weiter tippen.","2. Tap Next."),130);
    if(calMessage.length())line(calMessage,180,C_ORANGE,1);
    button(20,350,280,54,tr("Weiter","Next"),C_GREEN);
  } else if(step==Step::Taring)line(tr("Nullpunkt wird gesetzt ...","Setting the zero point ..."),120,C_TEXT,1);
  else if(step==Step::Weight) {
    line(tr("Bekanntes Gewicht","Place a known weight"),56);line(tr("auflegen und einstellen:","and enter its value:"),80);
    line(tr("Genauer mit schwerem Gewicht, z. B. 1000 g","Heavier is more accurate, e.g. 1000 g"),112,C_MUTED,1);
    drawReference();
    for(int i=0;i<6;i++)button(8+i*51,196,48,50,String(DELTAS[i]>0?"+":"")+String(DELTAS[i]),C_BLUE);
    drawMeasured();
    button(20,350,280,54,tr("Speichern","Save"),C_GREEN);
  } else {
    line(tr("Gespeichert.","Saved."),80,C_GREEN);
    line(tr("Anzeige jetzt:","Reading now:"),120);
    line(String(tr("Faktor: ","Factor: "))+String(hxCalibration,2),210,C_MUTED,1);
  }
  button(20,416,280,44,step==Step::Done?tr("Fertig","Done"):tr("Abbrechen","Cancel"),step==Step::Done?C_GREEN:C_PANEL);
}
void saveCalibration() {
  calMessage="";
  const float factor=lastRawNet/reference;
  if(!sampleFresh())calMessage=tr("Keine aktuellen Messwerte. HX711 und NFC pruefen.","No current readings. Check HX711 and NFC.");
  else if(fabsf(lastRawNet)<MIN_RAW)calMessage=tr("Kein Gewicht erkannt.","No weight detected.");
  else if(!stable)calMessage=tr("Bitte warten, bis der Messwert ruhig ist.","Please wait until the reading is steady.");
  else if(!isfinite(factor) || fabsf(factor)<1 || fabsf(factor)>1000000)calMessage=tr("Messwert unplausibel. Verkabelung pruefen.","Reading not plausible. Check the wiring.");
  else if(!preferences.putFloat("hxcal",factor))calMessage="Speichern fehlgeschlagen.";
  if(calMessage.length()) { drawMeasured();return; }
  preferences.putInt("calWeight",reference);
  hxCalibration=factor;
  requestedHxCalibration.store(factor);
  debugPrintf("[HX711] Am Display kalibriert: %.2f mit %d g\n",factor,reference);
  go(Step::Done);
}

// --- Spule für einen Tag wählen ---
String spoolTag;
size_t spoolOffset=0,spoolTotal=0;
constexpr size_t SPOOLS_PER_PAGE=6;
std::vector<SpoolChoice> choices;
void drawSpools() {
  title(tr("Welche Spule?","Which spool?"));
  spoolTotal=spoolmanChoices(choices,spoolOffset,SPOOLS_PER_PAGE);
  if(!spoolTotal)line(tr("Keine Spulen in Spoolman","No spools in Spoolman"),80);
  for(size_t i=0;i<choices.size();i++) {
    const int y=44+int(i)*52;
    screen.fillRoundRect(8,y,304,46,8,C_PANEL);
    screen.fillCircle(28,y+23,10,color565(choices[i].color));
    screen.drawCircle(28,y+23,10,C_TEXT);
    screen.setTextColor(C_TEXT);
    screen.setTextSize(2);
    screen.setCursor(48,y+7);
    screen.print(choices[i].line1.substring(0,21));
    screen.setTextColor(C_MUTED);
    screen.setTextSize(1);
    screen.setCursor(48,y+30);
    screen.print(choices[i].line2.substring(0,42));
  }
  if(spoolOffset)button(8,362,96,44,"<",C_BLUE);
  if(spoolOffset+SPOOLS_PER_PAGE<spoolTotal)button(216,362,96,44,">",C_BLUE);
  if(spoolTotal) {
    screen.setTextSize(1);screen.setTextColor(C_MUTED);screen.setCursor(140,380);
    screen.printf("%u / %u",unsigned(spoolOffset/SPOOLS_PER_PAGE+1),unsigned((spoolTotal+SPOOLS_PER_PAGE-1)/SPOOLS_PER_PAGE));
  }
  if(spoolTag.length()) {
    button(8,416,186,44,tr("NEUE SPULE","NEW SPOOL"),C_GREEN);
    button(200,416,112,44,tr("Zurueck","Back"),C_PANEL);
  } else button(8,416,304,44,tr("Abbrechen","Cancel"),C_PANEL);
}

// --- Info ---
void drawInfo() {
  infoDrawn=millis();
  title("Info");
  const bool online=WiFi.status()==WL_CONNECTED;
  int y=50;
  auto entry=[&](const char *name,const String &value,uint16_t color) {
    label(name,14,y,C_MUTED);
    line(value,y+12,color,value.length()>24?1:2);
    y+=42;
  };
  entry(tr("WLAN","WI-FI"),online?WiFi.localIP().toString()+"  "+String(WiFi.RSSI())+" dBm":String(tr("nicht verbunden","not connected")),online?C_GREEN:C_ORANGE);
  if(spoolmanMode())entry("SPOOLMAN",spoolmanMessage(),spoolmanOnline()?C_GREEN:C_ORANGE);
  if(spoolmanMode())entry(tr("OFFENE WIEGUNGEN","PENDING WEIGHINGS"),String(spoolmanPending()),spoolmanPending()?C_ORANGE:C_TEXT);
  entry(tr("NFC-LESER","NFC READER"),nfcReady?tr("bereit","ready"):nfcGivenUp()?tr("nicht gefunden","not found"):tr("wird gesucht ...","searching ..."),nfcReady?C_GREEN:C_ORANGE);
  entry(tr("WAEGEZELLE","LOAD CELL"),sampleFresh()?tr("misst","measuring"):tr("keine Messwerte","no readings"),sampleFresh()?C_GREEN:C_ORANGE);
  entry(tr("FREIER SPEICHER","FREE MEMORY"),String(usableHeap()/1024)+" KB",C_TEXT);
  entry(tr("LAUFZEIT","UPTIME"),String(millis()/3600000)+" h "+String(millis()/60000%60)+" min",C_TEXT);
  entry("FIRMWARE",FIRMWARE_VERSION,C_TEXT);
  if(nfcGivenUp())button(8,416,148,44,tr("NFC SUCHEN","FIND NFC"),C_PANEL);
  if(nfcGivenUp())button(164,416,148,44,tr("Zurueck","Back"),C_BLUE);
  else button(8,416,304,44,tr("Zurueck","Back"),C_BLUE);
}
// --- Daten einer Spule aus Spoolman ---
String detailTag,detailShown;
bool detailLifted=false;
String detailText(const SpoolDetails &s) {
  return String(s.id)+"|"+s.maker+"|"+s.material+"|"+s.name+"|"+s.color+"|"+s.location+"|"+String(s.nozzle)+"|"+String(s.bed)+"|"+
         String(s.remaining,1)+"|"+String(s.tare,1)+"|"+String(uint32_t(s.lastUsed))+"|"+String(s.hasRemaining)+String(s.hasTare);
}
void drawDetails() {
  SpoolDetails s;
  if(!spoolmanDetails(detailTag,s)) {
    detailShown="";
    title(tr("Spule","Spool"));
    line(tr("Nicht mehr in Spoolman","No longer in Spoolman"),80,C_ORANGE);
    button(8,416,304,44,tr("Zurueck","Back"),C_BLUE);
    return;
  }
  detailShown=detailText(s);
  title(String(tr("Spule Nr. ","Spool No. "))+String(s.id));
  screen.fillRoundRect(14,46,58,46,8,color565(s.color));
  screen.drawRoundRect(14,46,58,46,8,C_TEXT);
  screen.setTextColor(C_TEXT);
  screen.setTextSize(2);
  screen.setCursor(84,48);screen.print(s.material.substring(0,19));
  screen.setCursor(84,74);screen.print(s.maker.substring(0,19));
  line(s.name,106,C_TEXT,s.name.length()>24?1:2);
  int y=138;
  auto entry=[&](const char *name,const String &value) {
    label(name,14,y,C_MUTED);
    const bool known=value.length()>0;
    line(known?value:String(tr("nicht eingetragen","not entered")),y+13,known?C_TEXT:C_MUTED,value.length()>24?1:2);
    y+=53;
  };
  entry(tr("LAGERORT","LOCATION"),s.location);
  String heat;
  if(s.nozzle>0)heat=String(tr("Duese ","Nozzle "))+String(s.nozzle)+" C";
  if(s.bed>0)heat+=String(heat.length()?"  ":"")+tr("Bett ","Bed ")+String(s.bed)+" C";
  entry(tr("DRUCKTEMPERATUR","PRINT TEMPERATURE"),heat);
  entry(tr("REST","LEFT"),s.hasRemaining?String(lroundf(s.remaining))+" g":String());
  entry(tr("LEERGEWICHT","EMPTY WEIGHT"),s.hasTare?String(lroundf(s.tare))+" g":String());
  char when[20]="";
  tm local;
  if(s.lastUsed && localtime_r(&s.lastUsed,&local))strftime(when,sizeof(when),english.load()?"%Y-%m-%d %H:%M":"%d.%m.%Y %H:%M",&local);
  label(tr("ZULETZT BENUTZT","LAST USED"),14,y,C_MUTED);
  line(when[0]?when:tr("noch nie","never"),y+13,when[0]?C_TEXT:C_MUTED);
  button(8,416,304,44,tr("Zurueck","Back"),C_BLUE);
}
bool inside(int x,int y,int left,int top,int width,int height) {
  return x>=left && x<left+width && y>=top && y<top+height;
}
void close() { page=Page::None;choices.clear();draw(); }
}

void backlight(bool on) { lit=on;applyBacklight(); }

bool menuActive() {
#ifdef SPOOLMAN_TEST
  if(testHold)return true;
#endif
  return page!=Page::None;
}
void menuOpen() { page=Page::Main;restartAsked=0;menuDraw(); }
void menuOpenCalibrate() {
  page=Page::Calibrate;
  reference=constrain(preferences.getInt("calWeight",500),20,int(SCALE_MAX_WEIGHT_G)-100);
  calMessage="";
  go(Step::Empty);
}
void menuOpenSpools(const String &tag) { page=Page::Spools;spoolTag=tag;spoolOffset=0;menuDraw(); }
void menuOpenDetails(const String &tag) { page=Page::Details;detailTag=tag;detailLifted=!autoWeighLoaded();infoDrawn=millis();menuDraw(); }
void menuDraw() {
  if(page==Page::Main)drawMain();
  else if(page==Page::Calibrate)drawCalibrate();
  else if(page==Page::Spools)drawSpools();
  else if(page==Page::Info)drawInfo();
  else if(page==Page::Details)drawDetails();
}
void menuLive() {
  if(page==Page::Main && restartAsked && millis()-restartAsked>5000) { restartAsked=0;drawMain(); }
  else if(page==Page::Info && millis()-infoDrawn>5000)drawInfo();
  else if(page==Page::Spools && spoolTag.length() && activeId.length() && activeId!=spoolTag)close();
  else if(page==Page::Details) {
    // Die nächste aufgelegte Rolle soll ohne Umweg gewogen werden.
    if(sampleFresh() && liveWeight<20)detailLifted=true;
    if(detailLifted && sampleFresh() && liveWeight>=30) { close();return; }
    if(millis()-infoDrawn>2000) {
      infoDrawn=millis();
      SpoolDetails s;
      if(!spoolmanDetails(detailTag,s)?detailShown.length()>0:detailText(s)!=detailShown)drawDetails();
    }
  }
  if(page!=Page::Calibrate)return;
  if(step==Step::Taring) {
    // Erst ein Messwert nach der ausgeführten Tara zählt.
    if(tareRequested.load())sampleSeen=sampleCount();
    else if(sampleCount()!=sampleSeen && sampleFresh()) { go(Step::Weight);return; }
    if(millis()-stepAt>15000) {
      tareRequested.store(false);
      calMessage=tr("Keine Messwerte. HX711 und NFC pruefen.","No readings. Check HX711 and NFC.");
      go(Step::Empty);
    }
  } else if(sampleCount()!=sampleSeen || (step==Step::Weight && !sampleFresh())) {
    if(sampleCount()!=sampleSeen) {
      sampleSeen=sampleCount();
      rawBefore=rawNow;
      rawNow=lastRawNet;
      stable=fabsf(rawNow)>=MIN_RAW && fabsf(rawNow-rawBefore)<=max(200.0F,fabsf(rawNow)*0.005F);
      calMessage="";
    }
    if(step==Step::Weight)drawMeasured();
    else if(step==Step::Done) {
      screen.fillRect(14,150,292,30,C_BG);
      screen.setTextSize(3);screen.setTextColor(C_TEXT);screen.setCursor(14,152);
      screen.print(formatWeightLcd(liveWeight)+" g");
    }
  }
}
void menuTouch(int x,int y) {
  if(page==Page::Details) { if(y>=410)close();return; }
  if(page==Page::Info) {
    if(y>=410 && x<160 && nfcGivenUp()) {
      nfcRetry();
      drawInfo();
      infoDrawn=millis()-4500;  // Ergebnis gleich nach dem Versuch zeigen
    } else if(y>=410) { page=Page::Main;menuDraw(); }
    return;
  }
  if(page==Page::Spools) {
    if(y>=412) {
      if(spoolTag.length() && x<197)spoolmanCreateFromTouch(spoolTag);
      close();
      return;
    }
    if(y>=358) {
      if(x<110 && spoolOffset)spoolOffset-=SPOOLS_PER_PAGE;
      else if(x>=210 && spoolOffset+SPOOLS_PER_PAGE<spoolTotal)spoolOffset+=SPOOLS_PER_PAGE;
      else return;
      drawSpools();
      return;
    }
    const int index=(y-44)/52;
    if(y<44 || (y-44)%52>=46 || index>=int(choices.size()))return;
    const int chosen=choices[index].id;
    if(spoolTag.length()) { spoolmanLinkFromTouch(spoolTag,chosen);close(); }
    else { page=Page::None;choices.clear();autoWeighChoose(chosen);draw(); }
    return;
  }
  if(page==Page::Calibrate) {
    if(y>=412) {
      if(step==Step::Taring)tareRequested.store(false);
      page=Page::Main;
      menuDraw();
    } else if(inside(x,y,20,346,280,60)) {
      if(step==Step::Empty) { calMessage="";tareRequested.store(true);go(Step::Taring); }
      else if(step==Step::Weight)saveCalibration();
    } else if(step==Step::Weight && y>=190 && y<252) {
      reference=constrain(reference+DELTAS[constrain((x-8)/51,0,5)],20,int(SCALE_MAX_WEIGHT_G)-100);
      drawReference();
    }
    return;
  }
  const int index=(y-ROW_TOP)/ROW_STEP;
  if(y<ROW_TOP || index>=ROWS || (y-ROW_TOP)%ROW_STEP>=ROW_HEIGHT)return;
  if(index!=9)restartAsked=0;
  switch(index) {
    case 0:
      menuOpenCalibrate();
      return;
    case 1: if(spoolmanMode())autoWeighToggle();break;
    case 2: {
      size_t next=0;
      while(next<sizeof(LEVELS) && LEVELS[next]>=brightness())next++;
      percent=LEVELS[next%sizeof(LEVELS)];
      preferences.putUChar("lcdBright",percent);
      applyBacklight();
      break;
    }
    case 3: {
      constexpr unsigned choicesMin[]={1,5,10,30,60,0};
      unsigned next=1;
      for(unsigned i=0;i<6;i++)if(choicesMin[i]==displayMinutes.load())next=choicesMin[(i+1)%6];
      if(preferences.putUInt("lcdMinutes",next))displayMinutes=next;
      break;
    }
    case 4: toggleLed();break;
    case 5:
      weightDecimals=weightDecimals?0:1;
      preferences.putUChar("wdec",weightDecimals);
      break;
    case 6:
      page=Page::None;
      touchCalStep=0;
      draw();
      return;
    case 7: languageSet(!english.load());break;
    case 8: page=Page::Info;break;
    case 9:
      if(restartAsked)restartAt=millis()+300;
      restartAsked=millis();
      break;
    case 10: close();return;
  }
  menuDraw();
}

#ifdef SPOOLMAN_TEST
// Nur im Testbuild: Berührungen und Messwerte vorgeben, Bildspeicher auslesen.
void touchAt(int x,int y);
namespace {
int testX=-1,testY=-1;
uint32_t wifiOff=0;
bool sim=false,simReader=true,simCell=true;
String simTag;
float simGrams=0;
double simOffset=0;
}
bool testSensors() {
  static uint32_t last=0;
  if(!sim)return false;
  if(millis()-last<400)return true;
  last=millis();
  if(!simCell)return true;
  const float factor=requestedHxCalibration.load();
  const double raw=100000.0-7000.0*simGrams;
  scale.set_scale(factor);
  nfcReady=simReader;
  if(simReader)nfcRetry();
  else nfcGiveUp();
  // Wie in serviceSensors(): Unkalibriert liest der Leser dauernd.
  if(!scaleCalibrated() && !simTag.length() && activeId.length()) { activeId="";draw(); }
  const bool changed=(autoWeighWantsScan() || !scaleCalibrated()) && simTag.length() && activeId!=simTag;
  if(changed)lastScannedId=simTag;
  lastScanFinishedAt=millis();scanCompleted=true;
  if(tareRequested.exchange(false))simOffset=raw;
  lastRawNet=raw-simOffset;
  liveWeight=min(float(lastRawNet/factor),SCALE_MAX_WEIGHT_G);
  hxHasSample=true;
  if(changed) { activeId=simTag;draw(); }
  remoteSampleReady();
  return true;
}
void testService() {
  if(wifiOff && millis()-wifiOff>25000) { wifiOff=0;WiFi.reconnect(); }
  if(testStart) {
    testStart=false;testHold=!testHold;
    if(testHold) { Startup::begin();Startup::checkHardwareAndWifi(true);screen.setTextDatum(TL_DATUM);screen.setTextFont(1); }
    else draw();
  }
  if(testX>=0) { const int x=testX,y=testY;testX=-1;wakeDisplay=true;touchAt(x,y); } }
void testRoutes() {
  server.on("/api/test/touch",HTTP_POST,[](AsyncWebServerRequest *q) {
    InventoryLock guard;testX=q->arg("x").toInt();testY=q->arg("y").toInt();q->send(200);
  });
  server.on("/api/test/sim",HTTP_POST,[](AsyncWebServerRequest *q) {
    InventoryLock guard;sim=q->arg("on")!="0";simReader=q->arg("reader")!="0";simCell=q->arg("cell")!="0";simTag=q->arg("tag");simGrams=q->arg("g").toFloat();q->send(200);
  });
  server.on("/api/test/wifi",HTTP_POST,[](AsyncWebServerRequest *q) { q->send(200);InventoryLock guard;wifiOff=millis();WiFi.disconnect(); });
  server.on("/api/test/nowifi",HTTP_POST,[](AsyncWebServerRequest *q) { preferences.putBool("tnw",true);restartAt=millis()+500;q->send(200); });
  server.on("/api/test/startup",HTTP_POST,[](AsyncWebServerRequest *q) { InventoryLock guard;testStart=true;q->send(200); });
  server.on("/api/test/lang",HTTP_GET,[](AsyncWebServerRequest *q) { preferences.remove("lang");languageFromBrowser(q);q->send(200,"text/plain",english.load()?"en":"de"); });
  server.on("/api/test/heap",HTTP_GET,[](AsyncWebServerRequest *q) {
    q->send(200,"text/plain",String(usableHeap())+" min "+String(heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT))+" block "+String(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT)));
  });
  // Spannungen in mV (10 je Sekunde) durch die Ladeerkennung schicken, Antwort ist ein Zustand je Sekunde.
  server.on("/api/test/charge",HTTP_POST,[](AsyncWebServerRequest *q) {
    static ChargeDetector d;
    if(q->hasArg("state")) { d=ChargeDetector();if(q->arg("state").toInt())d.restore(PowerState(q->arg("state").toInt()),q->arg("volt").toFloat(),q->arg("level").toFloat()); }
    const String v=q->arg("mv");String out;
    int n=0;
    for(int at=0;at<int(v.length());) {
      int end=v.indexOf(',',at);if(end<0)end=v.length();
      d.sample(v.substring(at,end).toInt()/1000.0F);at=end+1;
      if(++n%10==0)out+=String(unsigned(d.state()));
    }
    q->send(200,"text/plain",out);
  });
  server.on("/api/test/screen",HTTP_GET,[](AsyncWebServerRequest *q) {
    q->send(q->beginChunkedResponse("application/octet-stream",[](uint8_t *out,size_t size,size_t index)->size_t {
      const size_t y=index/960;
      const size_t rows=min(size_t(480)-min(y,size_t(480)),size/960);
      if(y<480 && !rows)return RESPONSE_TRY_AGAIN;
      if(!rows)return 0;
      InventoryLock guard;
      for(size_t r=0;r<rows;r++)screen.readRectRGB(0,y+r,320,1,out+r*960);
      return rows*960;
    }));
  });
}
#endif
