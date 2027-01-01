#pragma once
#include <Arduino.h>

// Ablauf im Spoolman-Betrieb: Rolle auflegen -> Tag suchen -> ruhiges Gewicht
// abwarten -> senden -> Rolle abnehmen. Nur mit InventoryLock aufrufen.
enum class AutoPhase : uint8_t { Empty, Search, NoTag, Found };
void autoWeighLoad();             // Einstellung lesen
void autoWeighService();          // in jeder loop()
AutoPhase autoWeighPhase();
bool autoWeighEnabled();
bool autoWeighToggle();
bool autoWeighControlsReader();   // Waage misst: Leser nur bei Bedarf einschalten
bool autoWeighWantsScan();
void autoWeighChoose(int spool);  // Spule ohne NFC-Tag gewählt
bool isManualTag(const String &tag);
void autoWeighSearch();           // Suche erneut starten
void autoWeighManual();           // Rolle wurde per Taste gewogen
unsigned autoWeighSecondsLeft();
bool autoWeighNote(String &text,bool &ok);  // Hinweis zur aufgelegten Rolle
String autoWeighLastTag();        // zuletzt abgenommene, gewogene Rolle
