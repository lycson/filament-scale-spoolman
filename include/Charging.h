#pragma once
#include <Arduino.h>

// Der Laderegler TP4054 meldet dem ESP32 nicht, ob er lädt. Das lässt sich nur
// an der Akkuspannung ablesen. Gemessen am E32R35T mit 3000-mAh-Akku:
//   USB angesteckt: 3,96 V springen auf 4,24 V und bleiben dort ruhig.
//   USB ohne Akku (Schalter aus): 4,15 bis 4,22 V, ständig schwankend.
enum class PowerState:uint8_t { Unknown, Battery, Charging, NoBattery };

class ChargeDetector {
public:
  void sample(float volt);                    // etwa alle 100 ms
  void restore(PowerState state,float volt);  // Stand vor einem Neustart
  PowerState state() const { return state_; }
  float mean() const { return count_?mean_[0]:0; }
private:
  static constexpr int N=8;                   // Sekunden im Rückblick
  float mean_[N]={},square_[N]={};            // [0] ist die jüngste Sekunde
  int count_=0,samples_=0;
  float sum_=0,sumSquare_=0;
  PowerState state_=PowerState::Unknown;
  void push(float mean,float square);
  void evaluate();
};

void chargingBegin();
void chargingService();
PowerState powerState();
