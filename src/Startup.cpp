#include "App.h"
#include "Startup.h"
#include "Spoolman.h"
#include "SpoolmanLogo.h"
#include "DisplayMenu.h"

extern bool localReadFailed;

namespace Startup {
namespace {
// Farben, Spulensymbol, Schriften und Animation des AMS-Terminals.
constexpr uint16_t bg=0x08E4,card=0x19EB,mint=0x56D7,white=0xFFFF,gray=0xB658,amber=0xFD88;
enum Row { Wifi, Nfc, Cell, Sd, Server, Count };
const char *rowName(int i) {
  if(i==Server && spoolmanMode())return "Spoolman";
  switch(i) {
    case Wifi: return tr("WLAN","Wi-Fi");
    case Nfc: return "NFC";
    case Cell: return tr("Wiegezelle","Load cell");
    case Sd: return tr("SD-Karte","SD card");
    default: return "Spulenwerk";
  }
}
uint16_t colors[Count]={};
bool wide;
int left,top,center;
int dot=-1;
constexpr uint16_t orange=0xDBA6;  // Farbe des Spoolman-Logos
uint16_t accent() { return spoolmanMode()?orange:mint; }
bool online() { return WiFi.status()==WL_CONNECTED && uint32_t(WiFi.localIP())!=0; }

void text(const String &value,int x,int y,int font,uint16_t color,uint16_t background) {
  screen.setTextColor(color,background);
  screen.drawString(value,x,y,font);
}
void row(Row i,const String &value,uint16_t color) {
  int y=top+17+29*i;
  colors[i]=color;
  screen.fillCircle(left+15,y,5,color);
  screen.fillRect(left+121,y-10,174,21,card);
  text(value,left+207,y,2,color,card);
  debugPrintf("[START] %s: %s\n",rowName(i),value.c_str());
}
void footer(const String &value,uint16_t color=gray) {
  int y=top+169;
  screen.fillRect(left,y-10,304,21,bg);
  text(value,left+152,y,2,color,bg);
}
void animate() {
  int next=int((millis()/180)%5);
  if(dot==next)return;
  dot=next;
  for(int i=0;i<5;i++)screen.fillCircle(center-28+14*i,wide?247:274,3,i==dot?accent():card);
}
void wifiLine(bool configured) {
  if(online())row(Wifi,WiFi.localIP().toString(),mint);
  else if(wifiSetupMode)row(Wifi,"AP "+WiFi.softAPIP().toString(),amber);
  else row(Wifi,configured?tr("Verbinde ...","Connecting ..."):tr("Einrichtung","Setup"),gray);
}
}

void begin() {
  wide=screen.width()>screen.height();
  left=wide?170:8;
  top=wide?78:291;
  center=wide?84:160;
  const int y=wide?134:115;
  screen.setTextSize(1);
  screen.setTextDatum(MC_DATUM);
  screen.fillScreen(bg);
  if(spoolmanMode()) {
    const bool swap=screen.getSwapBytes();
    screen.setSwapBytes(true);
    screen.pushImage(center-SPOOLMAN_LOGO_SIZE/2,y-SPOOLMAN_LOGO_SIZE/2,SPOOLMAN_LOGO_SIZE,SPOOLMAN_LOGO_SIZE,SPOOLMAN_LOGO);
    screen.setSwapBytes(swap);
  } else {
    screen.fillCircle(center,y,67,card);
    for(int r:{54,49,44,39,34,29})screen.drawCircle(center,y,r,mint);
    screen.fillCircle(center,y,23,bg);
    screen.drawCircle(center,y,14,gray);
    screen.drawFastHLine(center,y+54,74,mint);
    screen.fillCircle(center+74,y+54,3,mint);
  }
  text(spoolmanMode()?"SPOOLMAN":"SPULENWERK",wide?322:center,wide?29:216,4,white,bg);
  text(tr("F I L A M E N T W A A G E","F I L A M E N T   S C A L E"),wide?322:center,wide?57:246,2,accent(),bg);
  animate();
  screen.fillRoundRect(left,top,304,150,14,card);
  for(int i=0;i<Count;i++) {
    text(rowName(i),left+70,top+17+29*i,2,white,card);
    row(Row(i),tr("Pruefe ...","Checking ..."),gray);
  }
  footer(String("v")+FIRMWARE_VERSION+tr("   Plattform leer lassen","   Keep the scale empty"));
  // Erst nach dem vollständigen ersten Bild beleuchten.
  backlight(true);
}

void checkHardwareAndWifi(bool configured) {
  const bool readerOk=nfcReady && nfcFieldIsOff();
  if(!ENABLE_PN532)row(Nfc,tr("Deaktiviert","Disabled"),gray);
  else row(Nfc,readerOk?tr("PN532 bereit","PN532 ready"):tr("Nicht gefunden","Not found"),readerOk?mint:amber);
  if(spoolmanMode())row(Sd,tr("Nicht benoetigt","Not needed"),gray);
  else if(!ENABLE_SD_CARD)row(Sd,tr("Deaktiviert","Disabled"),gray);
  else if(!sdReady || localReadFailed)row(Sd,sdReady?tr("Lesefehler","Read error"):tr("Keine Karte","No card"),amber);
  else row(Sd,String(tr("Bereit, ","Ready, "))+String(rolls.size())+tr(" Rollen"," rolls"),mint);
  wifiLine(configured);
  bool wifiDone=!configured || online();
  bool cellDone=true;
  if(!ENABLE_HX711)row(Cell,tr("Deaktiviert","Disabled"),gray);
  else if(!sensorMutex)row(Cell,tr("Sensorfehler","Sensor error"),amber);
  else if(!nfcFieldIsOff())row(Cell,tr("NFC-Feld unklar","NFC field unclear"),amber);
  else if(!isfinite(hxCalibration) || fabsf(hxCalibration)<1)row(Cell,tr("Faktor pruefen","Check factor"),amber);
  else {
    row(Cell,tr("Pruefe HX711 ...","Checking HX711 ..."),gray);
    cellDone=false;
  }

  // WLAN verbindet parallel. Keine NFC-Feldaktivierung während der ADC-Prüfung.
  const uint32_t start=millis();
  Samples samples;
  bool discarded=false;
  uint32_t last=0;
  while(!cellDone || !wifiDone) {
    const uint32_t elapsed=millis()-start;
    animate();
    if(!wifiDone && (online() || elapsed>=15000)){
      wifiDone=true;
      if(online())wifiLine(true);
      else row(Wifi,tr("Keine Verbindung","No connection"),amber);
    }
    if(!cellDone) {
      if(elapsed>=HX711_AFTER_NFC_DELAY_MS+1800) {
        row(Cell,tr("Keine Messwerte","No readings"),amber);
        cellDone=true;
      } else if(scale.is_ready() && (!samples.count || elapsed-last>=HX711_SAMPLE_INTERVAL_MS)) {
        long raw=scale.read();
        if(discarded && elapsed>=HX711_AFTER_NFC_DELAY_MS) {
          samples.add(raw);
          last=elapsed;
          if(samples.count==3) {
            cellDone=true;
            if(samples.valid()) {
              // Wie im Messbetrieb kommt die Tara aus genau einer Wandlung.
              scale.set_offset(samples.latest);
              tareRequested.store(false);
              hxReady=true;
              row(Cell,tr("HX711 bereit","HX711 ready"),mint);
            } else row(Cell,samples.saturated?tr("Messbereich","Out of range"):tr("Signal pruefen","Check signal"),amber);
          }
        }
        discarded=true;
      }
    }
    delay(8);
  }
}

void finish() {
  const uint32_t start=millis();
  Link previous=Link::Checking;
  bool first=true;
  while(true) {
    const Link state=inventoryLink();
    if(first || state!=previous) {
      first=false;
      previous=state;
      wifiLine(true);
      switch(state) {
        case Link::Local: row(Server,tr("Lokal","Local"),gray); break;
        case Link::Invalid: row(Server,tr("Kopplung pruefen","Check pairing"),amber); break;
        case Link::Offline: row(Server,tr("Kein WLAN","No Wi-Fi"),amber); break;
        case Link::Checking: row(Server,tr("Pruefe Kopplung ...","Checking pairing ..."),gray); break;
        case Link::Syncing: row(Server,tr("Lade Bestand ...","Loading spools ..."),gray); break;
        case Link::Connected: row(Server,tr("Verbunden","Connected"),mint); break;
        case Link::Conflict: row(Server,tr("Versionskonflikt","Version conflict"),amber); break;
        case Link::Blocked: row(Server,tr("Gesperrt","Locked"),amber); break;
        case Link::Failed: row(Server,tr("Verbindung pruefen","Check connection"),amber); break;
      }
    }
    if(state!=Link::Checking && state!=Link::Syncing)break;
    if(millis()-start>=9000) {
      row(Server,state==Link::Syncing?tr("Abgleich offen","Sync pending"):tr("Keine Antwort","No response"),amber);
      break;
    }
    animate();
    delay(30);
  }
  bool warning=false;
  for(auto color:colors)warning|=color==amber;
  footer(wifiSetupMode?tr("WLAN einrichten: FilamentScale","Set up Wi-Fi: FilamentScale"):warning?tr("Hinweise in WebUI pruefen","See web page for details"):tr("Waage bereit","Scale is ready"),warning?amber:mint);
  uint32_t shown=millis();
  while(millis()-shown<(warning?3200UL:1500UL)) {
    if(wifiSetupMode)dns.processNextRequest();
    animate();
    delay(20);
  }
  screen.setTextDatum(TL_DATUM);
  screen.setTextFont(1);
  screen.setTextSize(1);
}
}
