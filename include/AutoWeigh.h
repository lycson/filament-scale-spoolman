#pragma once
#include <Arduino.h>

// Ablauf im Spoolman-Betrieb: Rolle auflegen -> Tag suchen -> ruhiges Gewicht
// abwarten -> senden -> Rolle abnehmen. Nur mit InventoryLock aufrufen.
// Daneben TAG LESEN ohne Rolle: Read -> Shown. Dabei wird nie von selbst gewogen.
enum class AutoPhase : uint8_t { Empty, Search, NoTag, Found, Read, Shown };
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
bool autoWeighCanRead();          // TAG LESEN möglich: Leser da, Waage misst
void autoWeighRead();             // Tag ohne Rolle lesen
void autoWeighCancelRead();
bool autoWeighReadFailed();       // letzter Versuch ohne Tag beendet
bool autoWeighUnloaded();         // Tag gelesen, aber keine Rolle aufgelegt
bool autoWeighLoaded();           // Rolle liegt auf (auch während TAG LESEN)
bool autoWeighAskEmpty();         // true: erst nachfragen, ob die Spule leer ist
bool autoWeighEmptyAsked();       // Nachfrage läuft
void autoWeighManual();           // Rolle wurde per Taste gewogen
unsigned autoWeighSecondsLeft();
bool autoWeighNote(String &text,bool &ok);  // Hinweis zur aufgelegten Rolle
String autoWeighLastTag();        // zuletzt abgenommene, gewogene Rolle
