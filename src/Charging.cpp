#include "App.h"
#include "Charging.h"
#include <esp_system.h>

namespace {
  constexpr float JUMP_UP=0.12F;       // USB angesteckt
  constexpr float JUMP_DOWN=0.08F;     // USB abgezogen
  constexpr float CHARGER_MIN=4.225F;  // so hoch liegt ein Akku unter Last nie
  constexpr float NO_CELL_MIN=4.12F,NO_CELL_MAX=4.235F;       // Regler ohne Akku
  constexpr float RIPPLE_NO_CELL=0.013F,RIPPLE_CALM=0.010F;

  // Übersteht einen Neustart, aber keinen Stromausfall.
  struct Saved { uint32_t magic;uint32_t state;float volt; };
  constexpr uint32_t MAGIC=0x43484731;
  RTC_NOINIT_ATTR Saved saved;

  ChargeDetector detector;
  std::atomic<PowerState> current{PowerState::Unknown};
}

void ChargeDetector::push(float mean,float square) {
  for(int i=N-1;i>0;i--) { mean_[i]=mean_[i-1];square_[i]=square_[i-1]; }
  mean_[0]=mean;square_[0]=square;
  if(count_<N)count_++;
}
void ChargeDetector::restore(PowerState state,float volt) {
  state_=state;
  push(volt,0);
}
void ChargeDetector::sample(float volt) {
  // Bezogen auf 4 V, sonst fehlt float die Genauigkeit für die Streuung.
  const float x=volt-4.0F;
  sum_+=x;sumSquare_+=x*x;
  if(++samples_<10)return;
  const float mean=sum_/samples_;
  push(mean+4.0F,max(0.0F,sumSquare_/samples_-mean*mean));
  samples_=0;sum_=sumSquare_=0;
  evaluate();
}
void ChargeDetector::evaluate() {
  float low=mean_[0],high=mean_[0],average=0,within=0;
  for(int i=0;i<count_;i++) { low=min(low,mean_[i]);high=max(high,mean_[i]);average+=mean_[i]/count_;within+=square_[i]/count_; }
  float between=0;
  for(int i=0;i<count_;i++)between+=(mean_[i]-average)*(mean_[i]-average)/count_;
  const float ripple=sqrtf(within+between);
  const bool full=count_>=N;

  // Ohne Akku schwankt der Regler. Ein voller Akku im Betrieb kann ähnlich
  // aussehen, deshalb muss vorher das Anstecken erkannt worden sein.
  if(full && state_!=PowerState::Battery && low>NO_CELL_MIN && high<NO_CELL_MAX && ripple>RIPPLE_NO_CELL) {
    state_=PowerState::NoBattery;
    return;
  }
  if(count_>=4 && min(min(mean_[0],mean_[1]),min(mean_[2],mean_[3]))>CHARGER_MIN) {
    state_=PowerState::Charging;
    return;
  }
  if(count_>=3) {
    float before=mean_[2];
    for(int i=3;i<count_;i++)before=min(before,mean_[i]);
    if(state_!=PowerState::NoBattery && min(mean_[0],mean_[1])-before>JUMP_UP) {
      state_=PowerState::Charging;
      count_=2;  // denselben Sprung nicht noch einmal werten
      return;
    }
  }
  if(count_>=4) {
    float before=mean_[3];
    for(int i=4;i<count_;i++)before=max(before,mean_[i]);
    if(before-max(mean_[0],max(mean_[1],mean_[2]))>JUMP_DOWN) {
      // Ohne Akku hält nur USB die Waage am Laufen. Fällt die Spannung dann,
      // wurde der Akku zugeschaltet und nicht das Kabel abgezogen.
      state_=state_==PowerState::NoBattery?PowerState::Charging:PowerState::Battery;
      count_=2;
      return;
    }
  }
  if(!full)return;
  if(state_==PowerState::NoBattery && ripple<RIPPLE_CALM)state_=PowerState::Charging;
  if(state_==PowerState::Unknown && high<4.10F)state_=PowerState::Battery;
}

void chargingBegin() {
  if(saved.magic==MAGIC && esp_reset_reason()!=ESP_RST_POWERON && saved.state<=uint32_t(PowerState::NoBattery) && saved.volt>2.5F && saved.volt<4.6F)
    detector.restore(PowerState(saved.state),saved.volt);
  saved.magic=0;
  current=detector.state();
}
void chargingService() {
  static uint32_t last=0;
  if(millis()-last<100)return;
  last=millis();
  detector.sample(batteryVoltage());
  const PowerState now=detector.state();
  if(now!=current.load())debugPrintf("[AKKU] Zustand %u bei %.3f V\n",unsigned(now),detector.mean());
  current=now;
  if(detector.mean()>0)saved={MAGIC,uint32_t(now),detector.mean()};
}
PowerState powerState() { return current.load(); }
