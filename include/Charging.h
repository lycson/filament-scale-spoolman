#pragma once
#include <Arduino.h>

// Der Laderegler TP4054 meldet dem ESP32 nicht, ob er lädt. Das lässt sich nur
// an der Akkuspannung ablesen. Gemessen am E32R35T mit 3000-mAh-Akku:
//   USB angesteckt: 3,96 V springen auf 4,24 V und bleiben dort ruhig.
//   USB ohne Akku (Schalter aus): 4,15 bis 4,22 V, ständig schwankend.
//   Akku voll: der Regler schaltet ab, 4,25 V fallen auf 4,22 V und sinken
//   über acht Stunden ruhig auf 4,21 V.
enum class PowerState:uint8_t { Unknown, Battery, Charging, NoBattery, Full };

class ChargeDetector {
public:
  void sample(float volt);                    // etwa alle 100 ms
  void restore(PowerState state,float volt,float level=0);  // Stand vor einem Neustart
  PowerState state() const { return state_; }
  float mean() const { return count_?mean_[0]:0; }
  float level() const { return level_; }
private:
  static constexpr int N=8;                   // Sekunden im Rückblick
  float mean_[N]={},square_[N]={};            // [0] ist die jüngste Sekunde
  int count_=0,samples_=0;
  float sum_=0,sumSquare_=0;
  PowerState state_=PowerState::Unknown;
  // Das Ladeende ist nur im Minutenmittel sicher zu sehen.
  float minuteSum_=0;
  int seconds_=0,changed_=0,age_=0;
  float level_=0;  // beim Laden der Höchstwert, bei vollem Akku der Vergleichswert
  void push(float mean,float square);
  void evaluate();
  void evaluateMinute(float mean);
  void enter(PowerState state,float level);
};

void chargingBegin();
void chargingService();
PowerState powerState();
