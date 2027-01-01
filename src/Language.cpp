#include "App.h"
#include "Language.h"
#include "Spoolman.h"
#include "web/LanguageWeb.h"

std::atomic<bool> english{false};
namespace {
constexpr char KEY[]="lang";
std::atomic<bool> repaint{false};
void apply(bool toEnglish) {
  if(english.exchange(toEnglish)==toEnglish)return;
  repaint=true;
  spoolmanLanguageChanged();
}
}

void languageLoad() {
  if(preferences.isKey(KEY)) { english=preferences.getUChar(KEY)==1;return; }
  // Waagen, die schon vor der Sprachwahl liefen, bleiben deutsch.
  const bool known=preferences.getString("ssid").length()>0;
  if(known)preferences.putUChar(KEY,0);
  english=!known;
}
bool languageSet(bool toEnglish) {
  if(!preferences.putUChar(KEY,toEnglish?1:0))return false;
  apply(toEnglish);
  return true;
}
bool languageTakeRepaint() { return repaint.exchange(false); }
void languageFromBrowser(AsyncWebServerRequest *q) {
  if(preferences.isKey(KEY) || !q->hasHeader("Accept-Language"))return;
  String wanted=q->getHeader("Accept-Language")->value();
  wanted.toLowerCase();
  InventoryLock guard;
  apply(!wanted.startsWith("de"));
}
void languageRoutes() {
  // Übersetzt die deutschen Seiten im Browser. Auf Deutsch bleibt das Skript leer.
  server.on("/lang.js",HTTP_GET,[](AsyncWebServerRequest *q) {
    AsyncWebServerResponse *r=english.load()?
      q->beginResponse(200,"text/javascript; charset=utf-8",reinterpret_cast<const uint8_t*>(LANGUAGE_JS),sizeof(LANGUAGE_JS)-1):
      q->beginResponse(200,"text/javascript; charset=utf-8","");
    r->addHeader("Cache-Control","no-store");
    q->send(r);
  });
  server.on("/api/settings/language",HTTP_POST,[](AsyncWebServerRequest *q) {
    const String wanted=q->arg("lang");
    if(!q->hasHeader("X-Setup") || (wanted!="de" && wanted!="en")) { q->send(400);return; }
    InventoryLock guard;
    q->send(languageSet(wanted=="en")?200:500);
  });
}
