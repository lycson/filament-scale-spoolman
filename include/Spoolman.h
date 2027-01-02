#pragma once
#include <Arduino.h>
#include <vector>
#include "Startup.h"

// Direkte Anbindung an Spoolman (REST, HTTP). Alternative zu Spulenwerk.
// Spoolman ist die einzige Datenquelle; auf SD und Tags wird nichts geschrieben.
void spoolmanLoadConfig();   // nach preferences.begin(), vor dem Startbild
void spoolmanLanguageChanged();  // mit gehaltenem InventoryLock
bool spoolmanMode();         // Adresse hinterlegt?
void beginSpoolman();        // startet den Netzwerk-Task
void spoolmanRoutes();
void spoolmanPages();        // nur im Spoolman-Betrieb: eigene Startseite

// Alle folgenden Aufrufe nur mit gehaltenem InventoryLock.
bool spoolmanIdle();         // geladen und kein Auftrag offen
String spoolmanMessage();
bool spoolmanTakeRepaint();
bool spoolmanResultFor(const String &tag,String &text,bool &ok);
void spoolmanWeighFromTouch(const String &tag);
struct Roll;
Roll *spoolmanRoll(const String &id);  // nur kurz benutzen, der Platz wird wiederverwendet
void spoolmanForgetScan();   // nächstes Lesen neu melden, alte Ergebnismeldung löschen
bool spoolmanLighterThanEmpty(const String &tag,float gross);
Startup::Link spoolmanLink();

// Remote.cpp: frischer Messwert, der bei genau diesem Tag entstanden ist.
bool sampleFor(const String &tag);
bool sampleFresh();
bool scaleCalibrated();      // false, solange nur der Grundwert aus Config.h gilt
uint32_t sampleCount();

// Für das Menü am Display.
struct SpoolChoice { int id; String line1,line2,color; };
size_t spoolmanChoices(std::vector<SpoolChoice> &out,size_t offset,size_t count);  // liefert Gesamtzahl
void spoolmanLinkFromTouch(const String &tag,int spool);
void spoolmanCreateFromTouch(const String &tag);  // Platzhalter-Spule mit diesem Tag anlegen
size_t spoolmanPending();    // gespeicherte, noch nicht gesendete Wiegungen
String spoolmanManualTag(int spool);  // Kennung für eine von Hand gewählte Spule
struct SpoolWeights { float remaining=0,tare=0; bool hasRemaining=false,hasTare=false,placeholder=false; };
bool spoolmanWeights(const String &tag,SpoolWeights &out);
struct SpoolDetails {
  int id=0,nozzle=0,bed=0;  // Grad Celsius, 0 = nicht eingetragen
  String maker,material,name,color,location;
  float remaining=0,tare=0;
  bool hasRemaining=false,hasTare=false;
  time_t lastUsed=0;
};
bool spoolmanDetails(const String &tag,SpoolDetails &out);
bool spoolmanOnline();
void spoolmanBeforeRestart();  // letzten Stand in den Flash schreiben
