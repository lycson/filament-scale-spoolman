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
constexpr float MORE_G=50,LIGHTER_G=30;   // größere Abweichungen nur per Taste speichern
constexpr uint8_t STABLE_SAMPLES=3;

AutoPhase phase=AutoPhase::Empty;
bool enabled=true,saved=false;
uint32_t searchAt=0,foundAt=0,savedAt=0,seen=0;
float savedWeight=0,limit=NAN;
float history[STABLE_SAMPLES];
uint8_t samples=0;
String block,lastTag;

void enter(AutoPhase next) {
  phase=next;
  samples=0;
  block="";
  if(next!=AutoPhase::Found) { saved=false;limit=NAN; }
  if(next==AutoPhase::Search) { searchAt=millis();lastTag="";wakeDisplay=true; }
  if(next==AutoPhase::Found) { foundAt=millis();saved=false;limit=NAN;lastTag=""; }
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
  if(gross<s.tare-LIGHTER_G)return tr("Leichter als Leerspule? WIEGEN tippen","Lighter than empty spool? Tap WEIGH");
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
bool autoWeighWantsScan() { return phase==AutoPhase::Search && !menuActive(); }
void autoWeighSearch() { activeId="";lastScannedId="";nfcRetry();enter(AutoPhase::Search); }
void autoWeighManual() { block="";markSaved(liveWeight); }
unsigned autoWeighSecondsLeft() {
  const uint32_t used=millis()-searchAt;
  return used>=SEARCH_MS?0:(SEARCH_MS-used+999)/1000;
}
String autoWeighLastTag() { return lastTag; }
bool autoWeighNote(String &text,bool &ok) {
  if(phase!=AutoPhase::Found || saved)return false;
  if(isManualTag(activeId)) { text=tr("Richtige Spule? Dann SENDEN tippen","Right spool? Then tap SEND");ok=true;return true; }
  if(!enabled || !sampleFresh() || !scaleCalibrated())return false;
  ok=!block.length();
  text=ok?String(tr("Bitte loslassen, wird gewogen ...","Please let go, weighing ...")):block;
  return true;
}

void autoWeighService() {
  if(!spoolmanMode() || !ENABLE_HX711)return;
  // Beim Kalibrieren liegt ein Gewicht auf, das keine Rolle ist.
  if(menuActive() || touchCalStep<4) {
    samples=0;
    if(phase==AutoPhase::Search)searchAt=millis();
    return;
  }
  static bool readerSeen=false;
  readerSeen|=nfcReady;
  static bool readerWas=nfcReady;
  if(readerWas!=nfcReady) { readerWas=nfcReady;draw(); }
  if(activeId.length() && phase!=AutoPhase::Found)enter(AutoPhase::Found);
  else if(!activeId.length() && phase==AutoPhase::Found)enter(AutoPhase::Empty);
  if(phase==AutoPhase::Search && (nfcGivenUp() || millis()-searchAt>=SEARCH_MS))enter(AutoPhase::NoTag);

  if(!scaleCalibrated())return;
  if(seen==sampleCount() || !sampleFresh())return;
  seen=sampleCount();
  const float weight=liveWeight;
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
