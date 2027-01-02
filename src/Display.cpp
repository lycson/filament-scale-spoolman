#include "App.h"
#include "Charging.h"
#include "Spoolman.h"
#include "DisplayMenu.h"
#include "AutoWeigh.h"

PowerState shownPower=PowerState::Unknown;  // zuletzt gezeichnet
float batteryVoltage()  {
  return analogReadMilliVolts(PIN_BATTERY_ADC) * BATTERY_DIVIDER_FACTOR / 1000.0F;
}
int batteryPercent()  {
  return constrain((int)((batteryVoltage()-3.20F)*100.0F/1.00F),0,100);
}
void drawBattery(int x,int y)  {
  int p=batteryPercent(),w=22;
  const PowerState power=powerState();
  shownPower=power;
  screen.fillRect(x-1,y-4,w+5,18,C_HEADER);
  if(power==PowerState::NoBattery) {
    // Nur USB, der Akku ist abgeschaltet: Stecker mit Kabel statt Akku.
    screen.fillRect(x,y+4,7,2,C_TEXT);
    screen.fillRoundRect(x+6,y-1,10,12,3,C_TEXT);
    screen.fillRect(x+12,y-1,4,12,C_TEXT);
    screen.fillRect(x+16,y+1,6,2,C_TEXT);
    screen.fillRect(x+16,y+7,6,2,C_TEXT);
    return;
  }
  screen.drawRect(x,y,w,10,C_TEXT);
  screen.fillRect(x+w,y+3,2,4,C_TEXT);
  if(power==PowerState::Full) {
    // Haken, dunkel umrandet wie der Blitz.
    screen.fillRect(x+1,y+1,w-2,8,C_GREEN);
    for(int pass=0;pass<2;pass++)for(int i=pass?0:-1;i<(pass?3:4);i++) {
      const uint16_t c=pass?C_TEXT:C_HEADER;
      screen.drawLine(x+5,y+3+i,x+9,y+7+i,c);
      screen.drawLine(x+9,y+7+i,x+17,y-1+i,c);
    }
    return;
  }
  // Beim Laden misst der ESP32 den Regler, der Füllstand ist dann unbekannt.
  if(power!=PowerState::Charging) { screen.fillRect(x+1,y+1,(w-2)*p/100,8,p<20?C_RED:C_GREEN);return; }
  // Blitz aus zwei Dreiecken, dunkel umrandet, damit er sich vom Rahmen abhebt.
  for(int pass=0;pass<5;pass++) {
    const int dx=pass==0?-1:pass==1?1:0,dy=pass==2?-1:pass==3?1:0;
    const uint16_t c=pass==4?C_TEXT:C_HEADER;
    screen.fillTriangle(x+13+dx,y-2+dy,x+6+dx,y+5+dy,x+12+dx,y+5+dy,c);
    screen.fillTriangle(x+9+dx,y+11+dy,x+16+dx,y+4+dy,x+10+dx,y+4+dy,c);
  }
}
uint16_t color565(const String &hex) {
  if(hex.length()!=7 || hex[0]!='#')return C_BLUE;
  uint32_t rgb=strtoul(hex.c_str()+1,nullptr,16);
  return ((rgb>>19)&0x1F)<<11 | ((rgb>>10)&0x3F)<<5 | ((rgb>>3)&0x1F);
}
// Herstellersequenz aus LCDWIKI ST7796_Init.txt. Der ST7796U benötigt diese
// Power-, Gamma- und Command-Set-Konfiguration zusätzlich zur Standardinitialisierung.
void lcdCommand(uint8_t command, const uint8_t *data, size_t length)  {
  SPI.beginTransaction(SPISettings(40000000,MSBFIRST,SPI_MODE0));
  digitalWrite(PIN_TFT_CS,LOW);
  digitalWrite(PIN_TFT_DC,LOW);
  SPI.transfer(command);
  if(length) {
    digitalWrite(PIN_TFT_DC,HIGH);
    SPI.writeBytes(data,length);
  }
  digitalWrite(PIN_TFT_CS,HIGH);
  SPI.endTransaction();
}
void initSt7796u()  {
  const uint8_t d36[]= {
    0x48
  },d3a[]= {
    0x55
  },df0c3[]= {
    0xC3
  },df096[]= {
    0x96
  },db4[]= {
    0x01
  },db7[]= {
    0xC6
  };
  const uint8_t dc0[]= {
    0x80,0x45
  },dc1[]= {
    0x13
  },dc2[]= {
    0xA7
  },dc5[]= {
    0x20
  };
  const uint8_t de8[]= {
    0x40,0x8A,0x00,0x00,0x29,0x19,0xA5,0x33
  };
  const uint8_t de0[]= {
    0xD0,0x08,0x0F,0x06,0x06,0x33,0x30,0x33,0x47,0x17,0x13,0x13,0x2B,0x31
  };
  const uint8_t de1[]= {
    0xD0,0x0A,0x11,0x0B,0x09,0x07,0x2F,0x33,0x47,0x38,0x15,0x16,0x2C,0x32
  };
  const uint8_t df03c[]= {
    0x3C
  },df069[]= {
    0x69
  };
  lcdCommand(0x11);
  delay(120);
  lcdCommand(0x36,d36,1);
  lcdCommand(0x3A,d3a,1);
  lcdCommand(0xF0,df0c3,1);
  lcdCommand(0xF0,df096,1);
  lcdCommand(0xB4,db4,1);
  lcdCommand(0xB7,db7,1);
  lcdCommand(0xC0,dc0,2);
  lcdCommand(0xC1,dc1,1);
  lcdCommand(0xC2,dc2,1);
  lcdCommand(0xC5,dc5,1);
  lcdCommand(0xE8,de8,8);
  lcdCommand(0xE0,de0,14);
  lcdCommand(0xE1,de1,14);
  lcdCommand(0xF0,df03c,1);
  lcdCommand(0xF0,df069,1);
  delay(120);
  lcdCommand(0x29);
}
void label(const String &text, int x, int y, uint16_t color)  {
  screen.setTextSize(1);
  screen.setTextColor(color);
  screen.setCursor(x,y);
  screen.print(text);
}
void button(int x,int y,int w,int h,const String &text,uint16_t color)  {
  int size=text.length()>8 && int(text.length())*12+12>w?1:2;
  int charWidth=size==1?6:12;
  screen.fillRoundRect(x,y,w,h,8,color);
  screen.setTextColor(C_TEXT);
  screen.setTextSize(size);
  int tx=x+(w-text.length()*charWidth)/2;
  screen.setCursor(tx,y+(h-(size==1?8:16))/2);
  screen.print(text);
}
void buttonPressed(int x,int y,int w,int h,const String &text) {
  button(x,y,w,h,text,C_PRESSED);
  delay(60);
}
// Einheitliche Gewichtsformatierung für WebUI und LCD: 0 oder 1 Nachkommastelle
// wird in den Einstellungen gewählt; auf dem LCD wird das deutsche Komma genutzt.
String formatWeightLcd(float value) {
  // Verhindert -0 bzw. -0,0 durch minimale Messabweichungen um den Nullpunkt.
  if(fabsf(value)<(weightDecimals?0.05F:0.5F))value=0.0F;
  String text(value,static_cast<unsigned int>(weightDecimals));
  if(!english.load())text.replace(".",",");
  // String() füllt ganze Zahlen auf zwei Stellen auf, "0" stünde sonst zu weit rechts.
  text.trim();
  return text;
}
// Ohne Kalibrierung keine Zahl zeigen, die wie ein Messwert aussieht.
static String shownWeight(float value) { return scaleCalibrated()?formatWeightLcd(hxHasSample?value:0):String("--"); }
// Die Anzeige folgt erst ab einer spürbaren Änderung, sonst springt die letzte
// Stelle ständig. Gespeichert und gesendet wird immer der echte Messwert.
static float calmWeight() {
  static float shown=0;
  const float band=weightDecimals?0.3F:0.6F;
  if(fabsf(liveWeight-shown)>=band)shown=liveWeight;
  return fabsf(shown)<band?0:shown;
}
// Nur geänderte Ziffern neu zeichnen. Löschen und neu malen flackert sichtbar.
// draw() leert die Merker, weil es die Flächen selbst neu aufbaut.
struct LiveText { int x,y,size,width;uint16_t color;String shown; };
static LiveText liveTexts[]={{22,88,3,131,C_TEXT,""},{177,88,3,131,C_TEXT,""},{22,274,2,258,C_ORANGE,""}};
static int searchShown=-1;
#ifdef SPOOLMAN_TEST
static unsigned digitsDrawn=0;
#endif
static void drawLive(LiveText &t,const String &text) {
  if(text==t.shown)return;
  const int step=6*t.size;
  screen.setTextColor(t.color,C_PANEL);
  screen.setTextSize(t.size);
  for(unsigned i=0;i<text.length();i++) {
    if(i<t.shown.length() && t.shown[i]==text[i])continue;
    screen.setCursor(t.x+int(i)*step,t.y);
    screen.print(text[i]);
#ifdef SPOOLMAN_TEST
    digitsDrawn++;
#endif
  }
  if(text.length()!=t.shown.length()) {
    const int end=t.x+int(text.length())*step;
    screen.fillRect(end,t.y,t.x+t.width-end,8*t.size,C_PANEL);
    screen.setTextSize(t.size==3?1:t.size);
    screen.setCursor(end,t.y);
    screen.print(" g");
  }
  t.shown=text;
}
static size_t spoolOffset=0;
static bool touchCalRetry=false;
// Störungszeile zwischen Kopf und Gewicht. Nur die wichtigste Störung zeigen;
// kurze Aussetzer bis 10 s bleiben ohne Meldung.
static String currentAlert() {
  constexpr uint32_t GRACE_MS=10000;
  static uint32_t wifiOk=0,serverOk=0,scaleOk=0;
  const uint32_t now=millis();
  if(wifiSetupMode)wifiOk=serverOk=now;
  if(wifiSetupMode)return (preferences.isKey("ssid")?"WLAN wird gesucht, neu: Hotspot FilamentScale-":"Kein WLAN: Hotspot FilamentScale-")+String(uint32_t(ESP.getEfuseMac()&0xFFFFFF),HEX);
  const bool wifi=WiFi.status()==WL_CONNECTED;
  if(wifi)wifiOk=now;
  // Nach einem WLAN-Ausfall bekommt Spoolman wieder die volle Frist.
  if(!wifi || spoolmanOnline())serverOk=now;
  if(sampleFresh())scaleOk=now;
  if(now-wifiOk>GRACE_MS)return spoolmanMode()?tr("WLAN getrennt - Wiegungen werden gemerkt","No Wi-Fi - weighings are kept"):tr("WLAN getrennt","No Wi-Fi");
  if(spoolmanMode() && now-serverOk>GRACE_MS)return tr("Spoolman antwortet nicht - Wiegungen gemerkt","Spoolman not responding - weighings are kept");
  // Ohne Rolle steht dieser Hinweis schon groß im Hauptfeld.
  if(ENABLE_HX711 && activeId.length() && now-scaleOk>GRACE_MS)return tr("Waegezelle antwortet nicht - Kabel pruefen","Load cell not responding - check wires");
  if(ENABLE_PN532 && nfcGivenUp())return tr("NFC-Leser fehlt: Kabel, Schalter (I2C) pruefen","No NFC reader: check wires, switches (I2C)");
  return "";
}
static String shownAlert;
static void drawAlert() {
  screen.fillRect(0,36,320,11,shownAlert.length()?C_ORANGE:C_BG);
  if(shownAlert.length())label(shownAlert.substring(0,52),max(4,(320-int(shownAlert.length())*6)/2),38,C_BG);
}
// Dritte Zahl im Hauptfeld: ohne aufgelegte Rolle gibt es keine Differenz.
static float thirdValue(const Roll &r,float net) { return autoWeighUnloaded()?r.weight:net-r.weight; }
// Spule für die Taste SPULE: die erkannte oder die zuletzt gewogene.
static String detailsTag() {
  if(findRoll(activeId))return activeId;
  const String last=autoWeighLastTag();
  return !activeId.length() && findRoll(last)?last:String();
}
// Freies Feld im Spoolman-Betrieb: führt durch Auflegen und Ausrichten.
static void drawGuide() {
  const char *head=tr("Rolle auflegen","Place a spool");
  const char *line="";
  if(!sampleFresh()) { head=tr("Keine Messwerte","No readings");line=tr("Waegezelle antwortet nicht. Kabel pruefen.","Load cell not responding. Check wires."); }
  else if(!scaleCalibrated()) { head=tr("Erst kalibrieren","Calibrate first");line=tr("Bekanntes Gewicht holen, KALIBRIEREN tippen.","Get a known weight, then tap CALIBRATE."); }
  else if(autoWeighPhase()==AutoPhase::Read) { head=tr("Tag an den Leser","Tag to the reader");line=tr("Ohne Rolle. Es wird nichts gewogen.","No spool needed. Nothing is weighed."); }
  else if(autoWeighPhase()==AutoPhase::Search) { head=tr("Tag ausrichten","Align the tag");line=tr("Rolle langsam drehen, Tag zum Leser.","Turn the spool slowly, tag to reader."); }
  else if(autoWeighPhase()==AutoPhase::NoTag) { 
    head=nfcGivenUp()?tr("Welche Spule liegt auf?","Which spool is it?"):tr("Kein Tag gefunden","No tag found");
    line=nfcGivenUp()?tr("SPULE WAEHLEN tippen.","Tap CHOOSE SPOOL."):tr("SUCHEN: noch einmal. LISTE: Spule waehlen.","SEARCH: try again. LIST: choose spool.");
  }
  else if(liveWeight<-20) { head=tr("Nullpunkt falsch","Zero is off");line=tr("Waage leeren und TARA tippen.","Empty the scale and tap TARE."); }
  else if(autoWeighReadFailed())line=tr("Kein Tag gelesen. Naeher an den Leser halten.","No tag read. Hold it closer to the reader.");
  else if(autoWeighCanRead())line=tr("Oder TAG LESEN, ohne zu wiegen.","Or READ TAG, without weighing.");
  screen.print(head);
  label(line,22,219,C_MUTED);
  String text;
  bool ok=false;
  if(autoWeighPhase()==AutoPhase::Empty && spoolmanResultFor(autoWeighLastTag(),text,ok)) {
    label(tr("LETZTE ROLLE","LAST SPOOL"),22,258);
    label(text.substring(0,46),22,274,ok?C_GREEN:C_ORANGE);
  }
}
void draw()  {
  if(menuActive()) { menuDraw();return; }
  if(spoolMenu) {
    screen.fillScreen(C_BG);screen.setTextColor(C_TEXT);screen.setTextSize(2);screen.setCursor(22,30);screen.print(tr("Spulengewicht","Spool weight"));screen.setTextSize(1);screen.setCursor(22,55);screen.print(tr("Wert fuer aktive Rolle waehlen","Choose the value for this roll"));
    if(spoolOffset>=spoolTypes.size())spoolOffset=0;
    for(size_t i=spoolOffset;i<spoolTypes.size()&&i<spoolOffset+6;i++) {
      int bx=20+(i%2)*150,by=90+((i-spoolOffset)/2)*85;
      screen.fillRoundRect(bx,by,130,62,8,C_BLUE);screen.setTextColor(C_TEXT);
      // Der Spulenname ist bewusst doppelt so groß wie das Gewicht.
      screen.setTextSize(2);screen.setCursor(bx+8,by+10);screen.print(spoolTypes[i].name.substring(0,10));
      screen.setTextSize(1);screen.setCursor(bx+8,by+43);screen.printf("%.0f g",spoolTypes[i].weight);
    }
    if(spoolOffset)button(20,350,95,44,tr("Zurueck","Back"),C_BLUE);
    if(spoolOffset+6<spoolTypes.size())button(205,350,95,44,tr("Weiter","Next"),C_BLUE);
    screen.setTextSize(1);screen.setCursor(135,368);
    screen.printf("%u / %u",unsigned(spoolOffset/6+1),unsigned((spoolTypes.size()+5)/6));
    button(20,410,280,44,tr("Abbrechen","Cancel"),C_PANEL);
    return;
  }
  if(touchCalStep<4)  {
    screen.fillScreen(C_BG);
    screen.setTextColor(C_TEXT);
    screen.setTextSize(2);
    screen.setCursor(18,175);
    screen.print(tr("Touch kalibrieren","Calibrate touch"));
    screen.setTextSize(1);
    screen.setCursor(18,205);
    screen.print(touchCalRetry?tr("Zu ungenau. Bitte noch einmal, mit Stift.","Not accurate enough. Try again with a stylus."):tr("Kreuz genau in der Mitte antippen","Tap the exact center of the cross"));
    int x=TOUCH_CAL_X[touchCalStep],y=TOUCH_CAL_Y[touchCalStep];
    screen.drawCircle(x,y,18,C_ORANGE);
    screen.drawFastHLine(x-25,y,51,C_ORANGE);
    screen.drawFastVLine(x,y-25,51,C_ORANGE);
    screen.setCursor(18,230);
    screen.printf(tr("Punkt %d von 4","Point %d of 4"),touchCalStep+1);
    return;
  }
  screen.fillScreen(C_BG);
  screen.fillRect(0,0,320,36,C_HEADER);
  screen.setTextColor(C_TEXT);
  screen.setTextSize(2);
  screen.setCursor(10,10);
  screen.print(LangDE::APP);
  screen.setTextSize(1);
  screen.setCursor(210,14);
  screen.print(clockText());
  drawBattery(290,13);
  drawAlert();
  screen.fillRoundRect(10,48,145,96,10,C_PANEL);
  screen.fillRoundRect(165,48,145,96,10,C_PANEL);
  label(tr("GESAMTGEWICHT","TOTAL WEIGHT"),22,62);
  for(auto &t:liveTexts)t.shown="";
  searchShown=-1;
  drawLive(liveTexts[0],shownWeight(calmWeight()));
  label("MATERIAL",177,62);
  Roll*r=findRoll(activeId);
  const float net=max(0.0F,calmWeight()-(r?r->spoolWeight:0.0F));
  drawLive(liveTexts[1],shownWeight(net));
  screen.fillRoundRect(10,156,300,170,10,C_PANEL);
  if(r) {
    if(spoolmanMode()) {
      label(String(tr("SPULE ","SPOOL "))+r->spoolType+tr(" - LEER "," - EMPTY ")+String(lroundf(r->spoolWeight))+" g",22,170,C_GREEN);
      screen.fillRoundRect(226,164,74,36,8,color565(r->color));
      screen.drawRoundRect(226,164,74,36,8,C_TEXT);
    } else {
      label(tagQueued(activeId)?tr("NEUE ROLLE - SYNC OFFEN","NEW ROLL - SYNC PENDING"):inventoryWritable()?tr("AKTIVE ROLLE","ACTIVE ROLL"):tr("NFC ERKANNT - NUR LESEN","NFC FOUND - READ ONLY"),22,170,C_GREEN);
      screen.fillCircle(286,178,10,color565(r->color));
      screen.drawCircle(286,178,10,C_TEXT);
    }
    screen.setTextColor(C_MUTED);
    screen.setTextSize(1);
    screen.setCursor(22,187);
    screen.print("ID: ");
    screen.print(r->id.substring(0,28));
    screen.setTextColor(C_TEXT);
    screen.setTextSize(2);
    screen.setCursor(22,204);
    if(spoolmanMode()) {
      screen.print((r->material+" "+r->maker).substring(0,23));
      // Lange Farbnamen klein schreiben, statt sie abzuschneiden.
      const bool wide=r->name.length()<=23;
      screen.setTextSize(wide?2:1);
      screen.setCursor(22,wide?229:233);
      screen.print(r->name.substring(0,46));
    } else {
      screen.print(r->material);
      screen.setCursor(22,229);
      screen.print(r->maker);
      label(String(tr("SPULE: ","SPOOL: "))+r->spoolType,190,222);
      label(String(lroundf(r->spoolWeight))+" g Offset",190,232);
    }
    label(autoWeighUnloaded()?tr("REST LAUT SPOOLMAN","LEFT ACCORDING TO SPOOLMAN"):spoolmanMode()?tr("DIFFERENZ ZU SPOOLMAN","DIFFERENCE TO SPOOLMAN"):tr("VERBRAUCH SEIT LETZTER WIEGUNG","USED SINCE LAST WEIGHING"),22,258);
    String note;
    bool noteOk=false;
    if(spoolmanMode()) {
      bool show=autoWeighNote(note,noteOk);
      if(!show && spoolmanResultFor(activeId,note,noteOk)) {
        show=true;
        if(noteOk && !autoWeighUnloaded() && note.length()<=30 && !note.endsWith("..."))note+=tr(" - Rolle abnehmen"," - remove spool");
      }
      SpoolDetails details;
      if(show)label(note.substring(0,47),22,306,noteOk?C_GREEN:C_ORANGE);
      else if(autoWeighUnloaded() && spoolmanDetails(activeId,details) && details.location.length())
        label((String(tr("Lagerort: ","Location: "))+details.location).substring(0,47),22,306,C_TEXT);
    }
    // Verbrauch gemäß Datenmodell: aktuelles Materialgewicht minus zuletzt
    // in der Rollen-Datenbank gespeichertes Materialgewicht.
    drawLive(liveTexts[2],shownWeight(thirdValue(*r,net)));
  }
  else {
    screen.setTextColor(C_TEXT);
    screen.setTextSize(2);
    screen.setCursor(22,190);
    if(activeId.length()) {
      screen.print(tr("NFC erkannt","NFC tag found"));
      screen.setTextSize(1);
      screen.setCursor(22,219);
      screen.print(activeId.substring(0,42));
      screen.setCursor(22,244);
      String result;
      bool resultGood=false;
      if(spoolmanMode() && spoolmanResultFor(activeId,result,resultGood)) {
        screen.setTextColor(resultGood?C_GREEN:C_ORANGE);
        screen.print(result.substring(0,46));
      }
      else screen.print(spoolmanMode()?(inventoryWritable()?String(tr("Unbekannt - bitte Spule zuordnen","Unknown - please assign a spool")):spoolmanMessage().substring(0,42)).c_str():waitForRemoval?tr("Rolle bitte abnehmen","Please remove the roll"):!tagIdReliable?tr("Tag-Daten nicht lesbar","Tag data not readable"):!inventoryWritable()?tr("Bestand gesperrt - nur Anzeige","Inventory locked - display only"):tr("Neue Rolle: Auswahl im WebUI","New roll: choose in the web page"));
    } else if(spoolmanMode())drawGuide();
    else screen.print(tr("NFC-Tag an Leser halten","Hold tag to reader"));
  }
  button(6,344,74,62,tr("TARA","TARE"),C_GREEN);
  // Ohne aktive Rolle ist kein Spulengewicht wählbar. Die frei werdende Fläche
  // nutzt der größere Wiegen-Button; NFC-Tags werden weiterhin automatisch gelesen.
  if(!scaleCalibrated() && (r || !spoolmanMode() || !activeId.length()))button(84,344,230,62,tr("KALIBRIEREN","CALIBRATE"),C_ORANGE);
  else if(r && isManualTag(activeId)) {
    button(84,344,146,62,autoWeighEmptyAsked()?tr("LEER?","EMPTY?"):tr("SENDEN","SEND"),autoWeighEmptyAsked()?C_ORANGE:inventoryWritable()?C_GREEN:C_MUTED);
    button(236,344,78,62,tr("LISTE","LIST"),C_BLUE);
  }
  else if(r && autoWeighUnloaded())button(84,344,230,62,tr("TAG LESEN","READ TAG"),C_BLUE);
  else if(r && spoolmanMode())button(84,344,230,62,autoWeighEmptyAsked()?tr("WIRKLICH LEER?","REALLY EMPTY?"):tr("WIEGEN","WEIGH"),autoWeighEmptyAsked()?C_ORANGE:inventoryWritable()?C_GREEN:C_MUTED);
  else if(r) {
    button(84,344,152,62,tr("WIEGEN","WEIGH"),inventoryWritable()?C_GREEN:C_MUTED);
    button(240,344,74,62,tr("SPULE","SPOOL"),inventoryWritable()?C_BLUE:C_MUTED);
  }
  else if(autoWeighUnloaded()) {
    button(84,344,146,62,tr("ZUORDNEN","ASSIGN"),inventoryWritable()?C_BLUE:C_MUTED);
    button(236,344,78,62,tr("LESEN","READ"),C_BLUE);
  }
  else if(spoolmanMode() && activeId.length())button(84,344,230,62,tr("ZUORDNEN","ASSIGN"),inventoryWritable()?C_BLUE:C_MUTED);
  else if(spoolmanMode() && autoWeighPhase()==AutoPhase::NoTag && sampleFresh()) {
    if(nfcGivenUp())button(84,344,230,62,tr("SPULE WAEHLEN","CHOOSE SPOOL"),C_BLUE);
    else {
      button(84,344,112,62,tr("SUCHEN","SEARCH"),C_BLUE);
      button(202,344,112,62,tr("LISTE","LIST"),C_BLUE);
    }
  }
  else if(spoolmanMode() && autoWeighPhase()==AutoPhase::Read)button(84,344,230,62,tr("ABBRECHEN","CANCEL"),C_PANEL);
  else if(autoWeighPhase()==AutoPhase::Empty && autoWeighCanRead())button(84,344,230,62,tr("TAG LESEN","READ TAG"),C_BLUE);
  else button(84,344,230,62,tr("WIEGEN","WEIGH"),C_MUTED);
  if(spoolmanMode()) {
    button(6,412,151,38,tr("SPULE","SPOOL"),detailsTag().length()?C_BLUE:C_MUTED);
    button(163,412,151,38,tr("MENUE","MENU"),C_PANEL);
  } else button(6,412,308,38,tr("MENUE","MENU"),C_PANEL);
  if(spoolmanMode() && spoolmanPending())
    label(String(spoolmanPending())+(spoolmanPending()==1?tr(" Wiegung offen"," weighing pending"):tr(" Wiegungen offen"," weighings pending")),112,458,C_ORANGE);
  screen.setTextSize(1);
  screen.setTextColor(C_MUTED);
  screen.setCursor(10,458);
  screen.printf("v%s",FIRMWARE_VERSION);
  String ip=WiFi.status()==WL_CONNECTED?WiFi.localIP().toString():WiFi.softAPIP().toString();
  screen.setCursor(314-ip.length()*6,458);
  screen.print(ip);
}

// Aktualisiert nur die dynamischen Zahlenfelder. So bleibt die Gewichtsanzeige
// flüssig, ohne dass das komplette LCD bei jedem HX711-Messwert flackert.
void drawLiveWeight() {
  const String alert=currentAlert();
  const bool changed=alert!=shownAlert;
  shownAlert=alert;
  if(changed)debugPrintf("[STATUS] %s\n",alert.length()?alert.c_str():"Keine Stoerung");
  if(menuActive()) { menuLive();return; }
  if(spoolMenu || touchCalStep<4)return;
  if(changed)drawAlert();
  static uint32_t batteryDrawn=0;
  if(powerState()!=shownPower || millis()-batteryDrawn>60000) { batteryDrawn=millis();drawBattery(290,13); }
  static time_t lastMinute=-1;
  const time_t minute=time(nullptr)/60;
  if(minute!=lastMinute) {
    lastMinute=minute;
    screen.fillRect(210,14,78,10,C_HEADER);
    screen.setTextColor(C_TEXT);
    screen.setTextSize(1);
    screen.setCursor(210,14);
    screen.print(clockText());
  }

  Roll *r=findRoll(activeId);
  float netWeight=max(0.0F,calmWeight()-(r?r->spoolWeight:0.0F));

  drawLive(liveTexts[0],shownWeight(calmWeight()));
  drawLive(liveTexts[1],shownWeight(netWeight));
#ifdef SPOOLMAN_TEST
  static unsigned ticks=0;
  static float low=1e9F,high=-1e9F;
  low=min(low,liveWeight);high=max(high,liveWeight);
  if(++ticks>=40) { debugPrintf("[DRAW] %u Ziffern in %u Takten, Messwert %.2f bis %.2f g\n",digitsDrawn,ticks,low,high);ticks=digitsDrawn=0;low=1e9F;high=-1e9F; }
#endif

  if(spoolmanMode() && !activeId.length()) {
    // Hinweistext wechselt mit Messwerten und Nullpunkt, nicht nur mit der Phase.
    static int shown=-1;
    const int state=!sampleFresh()?0:!scaleCalibrated()?3:liveWeight<-20?1:autoWeighCanRead()?4:2;
    if(state!=shown) { shown=state;draw();return; }
    if((autoWeighPhase()==AutoPhase::Search || autoWeighPhase()==AutoPhase::Read) && nfcReady) {
      const unsigned left=autoWeighSecondsLeft();
      if(int(left)!=searchShown) {
        searchShown=left;
        screen.fillRect(20,240,280,40,C_PANEL);
        label(String(tr("Suche noch ","Searching, "))+String(left)+tr(" s"," s left"),22,242,C_ORANGE);
        screen.drawRect(22,258,276,12,C_MUTED);
        screen.fillRect(24,260,272*left/30,8,C_ORANGE);
      }
    }
  }
  if(r)drawLive(liveTexts[2],shownWeight(thirdValue(*r,netWeight)));
}

// Direkter XPT2046-Zugriff: vermeidet, dass eine Bibliothek den LCD-SPI-Bus erneut umbelegt.
uint16_t xptRead(uint8_t command)  {
  SPI.beginTransaction(SPISettings(2500000,MSBFIRST,SPI_MODE0));
  digitalWrite(PIN_TOUCH_CS,LOW);
  SPI.transfer(command);
  uint16_t value=(SPI.transfer(0)<<8)|SPI.transfer(0);
  digitalWrite(PIN_TOUCH_CS,HIGH);
  SPI.endTransaction();
  return value>>3;
}
void mapTouch(uint16_t rawX,uint16_t rawY,int &x,int &y)  {
  if(touchCal.valid) {
    x=constrain((int)(touchCal.ax*rawX+touchCal.bx*rawY+touchCal.cx),0,319);
    y=constrain((int)(touchCal.ay*rawX+touchCal.by*rawY+touchCal.cy),0,479);
  }
  else {
    x=constrain(map(rawX,TOUCH_MIN_X,TOUCH_MAX_X,0,320),0,319);
    y=constrain(map(rawY,TOUCH_MIN_Y,TOUCH_MAX_Y,0,480),0,479);
  }
}
// Ausgleichsebene durch alle vier Punkte (kleinste Fehlerquadrate).
bool solveTouchAxis(const int (&target)[4],float &a,float &b,float &c) {
  double mx=0,my=0,mt=0;
  for(int i=0;i<4;i++) { mx+=touchCalRaw[i][0]/4.0;my+=touchCalRaw[i][1]/4.0;mt+=target[i]/4.0; }
  double xx=0,xy=0,yy=0,xt=0,yt=0;
  for(int i=0;i<4;i++) {
    const double x=touchCalRaw[i][0]-mx,y=touchCalRaw[i][1]-my,t=target[i]-mt;
    xx+=x*x;xy+=x*y;yy+=y*y;xt+=x*t;yt+=y*t;
  }
  const double d=xx*yy-xy*xy;
  if(d<1e6)return false;
  a=(xt*yy-yt*xy)/d;
  b=(yt*xx-xt*xy)/d;
  c=mt-a*mx-b*my;
  return true;
}
void finishTouchCalibration()  {
  TouchCalibration next;
  bool good=solveTouchAxis(TOUCH_CAL_X,next.ax,next.bx,next.cx) && solveTouchAxis(TOUCH_CAL_Y,next.ay,next.by,next.cy);
  float worst=0;
  for(int i=0;good && i<4;i++) {
    const float x=next.ax*touchCalRaw[i][0]+next.bx*touchCalRaw[i][1]+next.cx;
    const float y=next.ay*touchCalRaw[i][0]+next.by*touchCalRaw[i][1]+next.cy;
    worst=max(worst,max(fabsf(x-TOUCH_CAL_X[i]),fabsf(y-TOUCH_CAL_Y[i])));
  }
  debugPrintf("[TOUCH] Kalibrierung: groesste Abweichung %.1f Pixel\n",worst);
  if(!good || worst>12) {
    // Ein daneben getippter Punkt darf nie gespeichert werden. Nach drei
    // Versuchen bleibt die bisherige Einstellung gültig.
    static uint8_t tries=0;
    touchCalRetry=++tries<3;
    touchCalStep=touchCalRetry?0:255;
    if(!touchCalRetry)tries=0;
    draw();
    return;
  }
  touchCalRetry=false;
  next.valid=true;
  touchCal=next;
  preferences.putFloat("tax",touchCal.ax);
  preferences.putFloat("tbx",touchCal.bx);
  preferences.putFloat("tcx",touchCal.cx);
  preferences.putFloat("tay",touchCal.ay);
  preferences.putFloat("tby",touchCal.by);
  preferences.putFloat("tcy",touchCal.cy);
  preferences.putBool("tcal2",true);
  debugPrintln("[TOUCH] Kalibrierung gespeichert");
  touchCalStep=255;
  draw();
}
std::atomic<unsigned> displayMinutes{5};
bool wakeDisplay=false;
void touchAt(int x,int y);
void handleTouch()  {
  static uint32_t lastInput=millis();
  static bool asleep=false;
  static unsigned oldMinutes=5;
  unsigned minutes=displayMinutes.load();
  static bool wasPressed=false;
  static unsigned long lastIdle=0;
  // Bei diesem Board bleibt T_IRQ bei einigen Touch-Modulen dauerhaft HIGH.
  // Deshalb entscheidet der tatsächlich gelesene XPT2046-Wert, nicht die IRQ-Leitung.
  uint16_t rawX=xptRead(0xD0),rawY=xptRead(0x90);
  bool pressed=(rawX>100 && rawY>100);
  // Beim Aufsetzen und Abheben springen die Rohwerte. Eine neue Berührung zählt
  // erst mit neun gültigen Werten in Folge; verwendet wird der Median.
  if(pressed && !wasPressed) {
    uint16_t xs[9],ys[9];
    delay(12);
    for(int i=0;i<9;i++) {
      xs[i]=xptRead(0xD0);
      ys[i]=xptRead(0x90);
      if(xs[i]<=100 || ys[i]<=100 || ys[i]>=4000)return;
      delay(1);
    }
    std::sort(xs,xs+9);
    std::sort(ys,ys+9);
    if(xs[7]-xs[1]>150 || ys[7]-ys[1]>150)return;
    rawX=xs[4];
    rawY=ys[4];
  }
  if(pressed || wakeDisplay || minutes!=oldMinutes || touchCalStep<4) {
    wakeDisplay=false;
    lastInput=millis();
    oldMinutes=minutes;
    if(asleep) {
      screen.writecommand(TFT_DISPON);
      backlight(true);
      asleep=false;
      wasPressed=pressed;
      return;
    }
  } else if(!asleep && minutes && millis()-lastInput>=minutes*60000UL) {
    backlight(false);
    screen.writecommand(TFT_DISPOFF);
    asleep=true;
  }
  if(!pressed)  {
    wasPressed=false;
    if(millis()-lastIdle>3000) {
      lastIdle=millis();
      debugPrintf("[TOUCH] Bereit (IRQ GPIO%d=%d, raw=%u/%u)\n",PIN_TOUCH_IRQ,digitalRead(PIN_TOUCH_IRQ),rawX,rawY);
    }
    return;
  }
  if(wasPressed)return;
  wasPressed=true;
  if(touchCalStep<4)  {
    touchCalRaw[touchCalStep][0]=rawX;
    touchCalRaw[touchCalStep][1]=rawY;
    debugPrintf("[TOUCH] Kalibrierpunkt %d: raw x=%u y=%u\n",touchCalStep+1,rawX,rawY);
    touchCalStep++;
    if(touchCalStep==4)finishTouchCalibration();
    else draw();
    return;
  }
  int x,y;
  mapTouch(rawX,rawY,x,y);
  debugPrintf("[TOUCH] raw x=%u y=%u -> x=%d y=%d\n",rawX,rawY,x,y);
  touchAt(x,y);
}
void touchAt(int x,int y) {
  if(menuActive()) { menuTouch(x,y);return; }
  if(!spoolMenu && y>=409) {
    const String tag=spoolmanMode() && x<160?detailsTag():String();
    if(tag.length())menuOpenDetails(tag);
    else if(!spoolmanMode() || x>=160)menuOpen();
    return;
  }
  // Wie beim Zeichnen: Ein unbekannter Tag lässt sich auch vorher zuordnen.
  if(!scaleCalibrated() && !spoolMenu && y>=340 && x>=80 && (findRoll(activeId) || !spoolmanMode() || !activeId.length())) {
    menuOpenCalibrate();
    return;
  }
  if(spoolmanMode() && y>=340 && x>=80 && !activeId.length() && autoWeighPhase()==AutoPhase::NoTag) {
    if(!nfcGivenUp() && x<199)autoWeighSearch();
    else if(sampleFresh())menuOpenSpools("");
    return;
  }
  if(spoolmanMode() && scaleCalibrated() && y>=340 && x>=80) {
    if(autoWeighPhase()==AutoPhase::Read) { autoWeighCancelRead();return; }
    const bool idle=autoWeighPhase()==AutoPhase::Empty && !activeId.length();
    if(autoWeighCanRead() && (idle || (autoWeighUnloaded() && (findRoll(activeId) || x>=233)))) { autoWeighRead();return; }
  }
  if(y>=340 && x>=233 && isManualTag(activeId)) { menuOpenSpools("");return; }
  if(!inventoryWritable() && (spoolMenu || x>=80))return;
  debugPrintf("[TOUCH] Berührung: display x=%d y=%d\n",x,y);
  if(spoolMenu) {
    if(y>=350 && y<394) {
      if(x>=20 && x<115 && spoolOffset)spoolOffset-=6;
      else if(x>=205 && x<300 && spoolOffset+6<spoolTypes.size())spoolOffset+=6;
      draw();return;
    }
    if(y>=410){spoolMenu=false;draw();return;}
    if(y<90 || y>=345 || (y-90)%85>=62 || x<20 || x>=300 || (x>=150 && x<170))return;
    int column=x>=160, row=(y-90)/85;
    size_t index=spoolOffset+row*2+column;
    if(index<spoolTypes.size() && findRoll(activeId)) {
      findRoll(activeId)->spoolWeight=spoolTypes[index].weight;
      findRoll(activeId)->spoolType=spoolTypes[index].name;
      saveDb();debugPrintf("[TOUCH] Spulenart: %s, Gewicht: %.0f g\n",spoolTypes[index].name.c_str(),spoolTypes[index].weight);
    }
    spoolMenu=false;draw();return;
  }
  if(!spoolmanMode() && tagIdReliable && inventoryWritable() && !findRoll(activeId) && activeId.length() && y>=140 && y<=205 && x>=235) {
    uint8_t pick=constrain((x-240)/75,0,2);
    if(!entryStep) {
      const char* m[]= {
        "PLA","PETG","ABS"
      };
      selectedMaterial=m[pick];
      entryStep=1;
    }
    else {
      const char* h[]= {
        "eSUN","Prusament","Andere"
      };
      rolls.push_back( {
        activeId,selectedMaterial,h[pick],"#3b82f6",liveWeight,liveWeight
      });
      saveDb();
      entryStep=0;
    }
    draw();
    return;
  }
  if(y<340) {
    debugPrintln("[TOUCH] Kein Aktionsbutton");
    return;
  }
  Roll*r=findRoll(activeId);
  if(x<80) {
    debugPrintln("[TOUCH] Button: Tara");
    buttonPressed(6,344,74,62,tr("TARA","TARE"));
    if(ENABLE_HX711) {
      tareRequested.store(true);
      debugPrintln("[HX711] Tara vorgemerkt für den nächsten sicheren Messwert");
    }
    draw();
    return;
  }
  if(!r && x>=80 && spoolmanMode() && activeId.length()) { menuOpenSpools(isManualTag(activeId)?String():activeId);return; }
  if(!r && x>=80) {
    debugPrintln("[TOUCH] Wiegen gesperrt: keine aktive Rolle");
    return;
  }
  if(spoolmanMode()) {
    debugPrintln("[TOUCH] Button: Wiegen (Spoolman)");
    if(autoWeighUnloaded())return;  // gerade keine Messwerte, nichts zu wiegen
    if(autoWeighAskEmpty()) { draw();return; }
    if(isManualTag(activeId))buttonPressed(84,344,146,62,tr("SENDEN","SEND"));
    else buttonPressed(84,344,230,62,tr("WIEGEN","WEIGH"));
    spoolmanWeighFromTouch(activeId);
    autoWeighManual();
    draw();
    return;
  }
  if(x>=80 && x<240) {
    debugPrintln("[TOUCH] Button: Wiegen");
    buttonPressed(84,344,r?152:230,62,tr("WIEGEN","WEIGH"));
    if(r) {
      r->previous=r->weight;
      r->weight=max(0.0F,liveWeight-r->spoolWeight);
      saveDb();
      bool written=inventoryResult()!=507 && writeTag(*r);
      debugPrintf("[NFC] Daten nach Wiegen schreiben: %s\n",written?"OK":"FEHLER");
      draw();
    }
    else debugPrintln("[TOUCH] Keine aktive Rolle zum Wiegen");
    return;
  }
  if(r && x>=240) {
    debugPrintln("[TOUCH] Button: Spulengewicht");
    buttonPressed(240,344,74,62,tr("SPULE","SPOOL"));
    spoolOffset=0;
    spoolMenu=true;
    draw();
  }
}
