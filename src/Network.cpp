#include "App.h"
#include <esp_sntp.h>

String clockText()  {
  time_t now=time(nullptr);
  if(now<1700000000)return "--:--";
  tm info;
  localtime_r(&now,&info);
  char out[18];
  strftime(out,sizeof(out),tr("%d.%m. %H:%M","%d %b %H:%M"),&info);
  return String(out);
}
void startWifiSetup()  {
  wifiSetupMode=true;
  WiFi.mode(WIFI_AP_STA);
  String ap="FilamentScale-"+String((uint32_t)(ESP.getEfuseMac()&0xFFFFFF),HEX);
  WiFi.softAP(ap.c_str(),AP_PASSWORD);
  dns.start(53,"*",WiFi.softAPIP());
  debugPrintf("[WLAN] Einrichtung: %s | http://%s\n",ap.c_str(),WiFi.softAPIP().toString().c_str());
}
// Nach einem Stromausfall startet die Waage schneller als der Router. Solange
// niemand den Hotspot nutzt, das gespeicherte WLAN weiter versuchen und ohne
// Neustart zurückwechseln: Ein Neustart würde eine liegende Rolle wegtarieren.
void serviceWifiSetup()  {
  constexpr uint32_t RETRY_MS=30000;
  static uint32_t lastTry=millis();
  if(!wifiSetupMode || restartAt || WiFi.softAPgetStationNum())return;
  if(WiFi.status()==WL_CONNECTED && uint32_t(WiFi.localIP())!=0)  {
    wifiSetupMode=false;
    dns.stop();
    WiFi.softAPdisconnect(true);
    debugPrintf("[WLAN] Wieder verbunden: http://%s\n",WiFi.localIP().toString().c_str());
    draw();
    return;
  }
  // Der alte Versuch läuft intern weiter und blockiert den neuen. Erst abbrechen,
  // eine halbe Sekunde später verbinden.
  static bool cancelled=false;
  if(millis()-lastTry<(cancelled?500:RETRY_MS))return;
  lastTry=millis();
  cancelled=!cancelled;
  if(cancelled) { WiFi.disconnect();return; }
  const String ssid=preferences.getString("ssid"),pass=preferences.getString("pass");
  if(!ssid.length())return;
  debugPrintln("[WLAN] Gespeichertes Netzwerk wird erneut versucht");
  WiFi.begin(ssid.c_str(),pass.c_str());
}
// NTP arbeitet intern stets in UTC. Die POSIX-Zeitzone berechnet MEZ/MESZ
// korrekt am jeweiligen Umschalttag (anders als ein festes Sommerzeit-Offset).
std::atomic<uint32_t> ntpSyncs{0};  // zählt echte Antworten eines Zeitservers
constexpr char NTP_TIMEZONE[] = "CET-1CEST,M3.5.0,M10.5.0/3";
void initClockZone() {
  setenv("TZ",NTP_TIMEZONE,1);
  tzset();
}
bool timeIsValid()  {
  return time(nullptr) > 1700000000;
}
// SNTP löst den Host im Hintergrund auf, ohne den Startbildschirm zu blockieren.
void configureNtp(bool force)  {
  if(ntpConfigured && !force)return;
  if(WiFi.status()!=WL_CONNECTED)  {
    debugPrintln("[NTP] Kein WLAN – Abgleich wird wiederholt");
    return;
  }
  String server=preferences.getString("ntp","de.pool.ntp.org");
  server.trim();
  if(!server.length())server="de.pool.ntp.org";
  if(serverMode()) {
    lastNtpAttempt=millis();
    requestServerTime();
    ntpConfigured=true;
    return;
  }
  sntp_set_time_sync_notification_cb([](timeval *) { ++ntpSyncs; });
  configTzTime(NTP_TIMEZONE,server.c_str(),"pool.ntp.org","time.google.com");
  debugPrintf("[NTP] Abgleich gestartet: %s\n",server.c_str());
  ntpConfigured=true;
  lastNtpAttempt=millis();
}
// Bei einem manuellen Abgleich wartet diese Funktion bis zu 20 Sekunden.
// Im Dauerbetrieb erfolgt der nächste Versuch über loop(), ohne das WebUI zu blockieren.
bool syncNtpAtStart(bool waitForAnswer)  {
  configureNtp(true);
  if(serverMode())return timeIsValid();
  if(WiFi.status()!=WL_CONNECTED)return false;
  if(!waitForAnswer)return timeIsValid();
  tm t;
  unsigned long until=millis()+20000;
  while(millis()<until)  {
    if(getLocalTime(&t,1000))  {
      debugPrintf("[NTP] Zeit synchronisiert: %s\n",clockText().c_str());
      return true;
    }
    delay(250);
  }
  debugPrintln("[NTP] Keine Antwort. DNS/Router prüfen: UDP-Port 123 muss erlaubt sein.");
  return false;
}
// Prüft über einen standardisierten 204-Endpunkt, ob WLAN auch Internetzugang hat.
void checkInternet()  {
  if(serverMode())return;
  if(WiFi.status()!=WL_CONNECTED) {
    internetAvailable=false;
    return;
  }
  HTTPClient http;
  http.setTimeout(3000);
  http.begin("http://connectivitycheck.gstatic.com/generate_204");
  int code=http.GET();
  internetAvailable=(code==204||code==200);
  http.end();
  debugPrintf("[NET] Internet: %s\n",internetAvailable?"erreichbar":"nicht erreichbar");
}
// Core 0: WLAN/WebUI laufen dort bereits intern. Die Internetprüfung wird
// bewusst ebenfalls dort ausgeführt, damit Core 1 frei für LCD, Touch, NFC
// und HX711 bleibt. Der Task wartet zwischen den Prüfungen 30 Sekunden.
void networkMonitorTask(void *) {
  for(;;) {
    checkInternet();
    vTaskDelay(pdMS_TO_TICKS(30000));
  }
}
String scannedNetworks()  {
  int n=WiFi.scanNetworks();
  String out="[";
  for(int i=0;
  i<n;
  i++) {
    if(i)out+=',';
    out+='\"';
    out+=esc(WiFi.SSID(i));
    out+='\"';
  }
  WiFi.scanDelete();
  return out+"]";
}
