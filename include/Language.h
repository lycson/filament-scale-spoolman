#pragma once
#include <Arduino.h>
#include <atomic>

// Sprache für Display, Meldungen und Weboberfläche: Deutsch oder Englisch.
// Beide Texte stehen direkt nebeneinander: tr("Zurueck","Back").
extern std::atomic<bool> english;
inline const char *tr(const char *de,const char *en) { return english.load()?en:de; }

void languageLoad();                 // nach preferences.begin(), vor dem Startbild
bool languageSet(bool toEnglish);    // speichern und Anzeige neu zeichnen
void languageRoutes();
bool languageTakeRepaint();

class AsyncWebServerRequest;
// Ersteinrichtung: Sprache des Handys übernehmen, solange nichts gewählt ist.
void languageFromBrowser(AsyncWebServerRequest *q);
