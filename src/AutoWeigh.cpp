#include "App.h"
#include "AutoWeigh.h"
#include "DisplayMenu.h"
#include "Spoolman.h"

namespace {
constexpr float LOAD_ON=30,LOAD_OFF=20;   // g, Abstand verhindert Flattern
constexpr uint32_t SEARCH_MS=30000;
constexpr uint32_t SETTLE_MS=2000;        // Zeit zum Loslassen nach dem Tag-Fund
constexpr uint32_t CORRECT_MS=30000;      // so lange wird ein geänderter Wert nachgereicht
constexpr float STABLE_G=2,CORRECT_G=3;
constexpr float MORE_G=50;                // größere Abweichungen nur per Taste speichern
constexpr uint32_t SHOWN_MS=120000;       // so lange bleibt ein ohne Rolle gelesener Tag stehen
constexpr uint32_t ASK_MS=8000;           // Nachfrage "wirklich leer?"
constexpr uint8_t STABLE_SAMPLES=3;

AutoPhase phase=AutoPhase::Empty;
bool enabled=true,saved=false;
uint32_t searchAt=0,foundAt=0,savedAt=0,seen=0;
float savedWeight=0,limit=NAN;
float history[STABLE_SAMPLES];
uint8_t samples=0;
String block,lastTag;
uint32_t shownAt=0,emptyAsked=0;
bool loaded=false,lifted=false,readFailed=false;
uint8_t loadedSamples=0;

void enter(AutoPhase next) {
  phase=next;
  samples=0;
  block="";
  emptyAsked=0;
  readFailed=false;
  if(next!=AutoPhase::Found) { saved=false;limit=NAN; }
  if(next==AutoPhase::Search) { searchAt=millis();lastTag="";wakeDisplay=true; }
  if(next==AutoPhase::Found) { foundAt=millis();saved=false;limit=NAN;lastTag=""; }
  if(next==AutoPhase::Read) { searchAt=millis();lastTag="";wakeDisplay=true; }
  if(next==AutoPhase::Shown) { shownAt=millis();lifted=false;loadedSamples=0;wakeDisplay=true; }
  draw();
}
bool stable(float value) {
  for(uint8_t i=STABLE_SAMPLES-1;i;--i)history[i]=history[i-1];
  history[0]=value;
  if(samples<STABLE_SAMPLES)++samples;
  if(samples<STABLE_SAMPLES)return false;
  float low=value,high=value;
  for(float h:history) { low=min(low,h);high=max(high,h); }
  return high-low<=STABLE_G;
}
void markSaved(float weight) {
  if(!saved)savedAt=millis();
  saved=true;
  savedWeight=weight;
}
// Ohne Tastendruck nur plausible Werte senden. Leer = in Ordnung.
String check(float gross) {
  SpoolWeights s;
  if(!spoolmanWeights(activeId,s))return tr("Spule nicht gefunden","Spool not found");
  if(s.placeholder)return tr("Jetzt in Spoolman das Filament waehlen","Now choose the filament in Spoolman");
  if(!s.hasTare)return tr("Leergewicht fehlt in Spoolman","Empty weight missing in Spoolman");
  // Bei einer Korrektur zählt der Rest vor der ersten Speicherung.
  if(!isfinite(limit) && s.hasRemaining)limit=s.remaining;
  // Auch eine Hand auf der Waage darf eine volle Spule nie auf 0 g setzen.
  if(spoolmanLighterThanEmpty(activeId,gross))return tr("Leichter als Leerspule - nicht gespeichert","Lighter than empty spool - not saved");
  if(isfinite(limit) && gross-s.tare>limit+MORE_G)return tr("Mehr als in Spoolman? WIEGEN tippen","More than in Spoolman? Tap WEIGH");
  return "";
}
}

void autoWeighLoad() { enabled=preferences.getBool("autoWeigh",true); }
AutoPhase autoWeighPhase() { return phase; }
bool autoWeighEnabled() { return enabled; }
bool autoWeighToggle() {
  if(preferences.putBool("autoWeigh",!enabled))enabled=!enabled;
  return enabled;
}
// Ohne NFC steht "NR-45" an der Stelle des Tags. Gesendet wird dann nur auf
// Tastendruck: Eine falsch angetippte Spule fiele sonst nicht auf.
bool isManualTag(const String &tag) { return tag.startsWith("NR-"); }
void autoWeighChoose(int spool) {
  activeId=lastScannedId=spoolmanManualTag(spool);
  if(activeId.length())enter(AutoPhase::Found);
}
bool autoWeighControlsReader() {
  // Unkalibriert ist keine Auflage erkennbar, dann liest der Leser dauernd.
  return scaleCalibrated() && spoolmanMode() && ENABLE_HX711 && nfcReady && nfcFieldIsOff() && sampleFresh();
}
bool autoWeighWantsScan() { return (phase==AutoPhase::Search || phase==AutoPhase::Read) && !menuActive(); }
void autoWeighSearch() { activeId="";lastScannedId="";nfcRetry();enter(AutoPhase::Search); }
bool autoWeighCanRead() { return spoolmanMode() && scaleCalibrated() && sampleFresh() && nfcReady && !nfcGivenUp(); }
void autoWeighRead() {
  spoolmanForgetScan();  // denselben Tag noch einmal melden, damit Spoolman die Spule öffnet
  activeId="";
  lastScannedId="";
  enter(AutoPhase::Read);
}
void autoWeighCancelRead() { if(phase==AutoPhase::Read)enter(AutoPhase::Empty); }
bool autoWeighReadFailed() { return readFailed; }
bool autoWeighUnloaded() { return phase==AutoPhase::Shown && !loaded; }
bool autoWeighLoaded() { return phase==AutoPhase::Empty || phase==AutoPhase::Read?false:phase!=AutoPhase::Shown || loaded; }
bool autoWeighAskEmpty() {
  if(emptyAsked || !sampleFresh() || !spoolmanLighterThanEmpty(activeId,liveWeight)) { emptyAsked=0;return false; }
  emptyAsked=max<uint32_t>(1,millis());
  return true;
}
bool autoWeighEmptyAsked() { return emptyAsked; }
void autoWeighManual() { block="";markSaved(liveWeight); }
unsigned autoWeighSecondsLeft() {
  const uint32_t used=millis()-searchAt;
  return used>=SEARCH_MS?0:(SEARCH_MS-used+999)/1000;
}
String autoWeighLastTag() { return lastTag; }
bool autoWeighNote(String &text,bool &ok) {
  if(emptyAsked) { text=tr("Leichter als Leerspule. Nochmal tippen = leer","Lighter than empty spool. Tap again = empty");ok=false;return true; }
  if(phase!=AutoPhase::Found || saved)return false;
  if(isManualTag(activeId)) { text=tr("Richtige Spule? Dann SENDEN tippen","Right spool? Then tap SEND");ok=true;return true; }
  if(!enabled || !sampleFresh() || !scaleCalibrated())return false;
  ok=!block.length();
  text=ok?String(tr("Bitte loslassen, wird gewogen ...","Please let go, weighing ...")):block;
  return true;
}

void autoWeighService() {
  if(!spoolmanMode() || !ENABLE_HX711)return;
  if(emptyAsked && millis()-emptyAsked>ASK_MS) { emptyAsked=0;draw(); }
  // Beim Kalibrieren liegt ein Gewicht auf, das keine Rolle ist.
  if(menuActive() || touchCalStep<4) {
    samples=0;
    if(phase==AutoPhase::Search || phase==AutoPhase::Read)searchAt=millis();
    shownAt=millis();
    return;
  }
  static bool readerSeen=false;
  readerSeen|=nfcReady;
  static bool readerWas=nfcReady;
  if(readerWas!=nfcReady) { readerWas=nfcReady;draw(); }
  if(activeId.length() && phase==AutoPhase::Read)enter(AutoPhase::Shown);
  else if(activeId.length() && phase!=AutoPhase::Found && phase!=AutoPhase::Shown)enter(AutoPhase::Found);
  else if(!activeId.length() && (phase==AutoPhase::Found || phase==AutoPhase::Shown))enter(AutoPhase::Empty);
  if(phase==AutoPhase::Read && (nfcGivenUp() || millis()-searchAt>=SEARCH_MS)) { enter(AutoPhase::Empty);readFailed=true;draw(); }
  if(phase==AutoPhase::Search && (nfcGivenUp() || millis()-searchAt>=SEARCH_MS))enter(AutoPhase::NoTag);

  if(!scaleCalibrated())return;
  if(seen==sampleCount() || !sampleFresh())return;
  seen=sampleCount();
  const float weight=liveWeight;
  const bool wasLoaded=loaded;
  loaded=weight>=(loaded?LOAD_OFF:LOAD_ON);
  if(phase==AutoPhase::Read)return;  // erst den Tag, das Gewicht spielt keine Rolle
  if(phase==AutoPhase::Shown) {
    if(!loaded) {
      lifted=true;
      loadedSamples=0;
      if(millis()-shownAt>SHOWN_MS) { activeId="";lastScannedId="";enter(AutoPhase::Empty);return; }
    } else if(lifted && ++loadedSamples>=2) {
      // Jetzt liegt etwas Neues auf. Es kann eine andere Rolle sein, also neu suchen.
      activeId="";
      lastScannedId="";
      nfcRetry();
      enter(AutoPhase::Search);
      return;
    }
    if(loaded!=wasLoaded)draw();
    return;
  }
  if(weight<LOAD_OFF) {
    if(phase==AutoPhase::Empty)return;
    const String tag=saved?activeId:String();
    activeId="";
    lastScannedId="";
    enter(AutoPhase::Empty);
    if(tag.length()) { lastTag=tag;draw(); }
    return;
  }
  if(phase==AutoPhase::Empty) {
    if(weight<LOAD_ON)return;
    // Ein Leser, der schon einmal da war, bekommt je Rolle einen neuen Versuch.
    if(readerSeen)nfcRetry();
    if(nfcGivenUp()) { wakeDisplay=true;enter(AutoPhase::NoTag); }
    else enter(AutoPhase::Search);
    return;
  }
  if(phase!=AutoPhase::Found)return;
  const bool calm=stable(weight);
  if(!enabled || isManualTag(activeId) || !calm || millis()-foundAt<SETTLE_MS || !findRoll(activeId) || !spoolmanIdle())return;
  // Lag noch eine Hand auf der Rolle, wird der richtige Wert nachgereicht.
  if(saved && (millis()-savedAt>CORRECT_MS || fabsf(weight-savedWeight)<=CORRECT_G))return;
  const String problem=check(weight);
  if(problem.length()) {
    if(!saved && problem!=block) { block=problem;draw(); }
    return;
  }
  block="";
  spoolmanWeighFromTouch(activeId);
  markSaved(weight);
  debugPrintf("[AUTO] Gewogen: %s, %.1f g\n",activeId.c_str(),weight);
  draw();
}
