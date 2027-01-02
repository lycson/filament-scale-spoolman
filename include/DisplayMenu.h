#pragma once
#include <Arduino.h>

// Einstellungen und Spulenauswahl am Touchscreen. Nur mit InventoryLock aufrufen.
bool menuActive();
void menuOpen();
void menuOpenCalibrate();
void menuOpenSpools(const String &tag);  // Spule für einen unbekannten Tag wählen
void menuOpenDetails(const String &tag);  // Spoolman-Daten einer Spule
void menuDraw();
void menuLive();                         // Messwerte im Menü, etwa alle 250 ms
void menuTouch(int x,int y);

// Hintergrundbeleuchtung per PWM; ersetzt direktes Schalten von GPIO27.
void backlight(bool on);

#ifdef SPOOLMAN_TEST
void testRoutes();
void testService();
bool testSensors();
#endif
