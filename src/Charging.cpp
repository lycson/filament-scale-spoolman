#include "App.h"
#include "Charging.h"
#include <esp_system.h>

namespace {
  constexpr float JUMP_UP=0.12F;       // USB angesteckt
  constexpr float JUMP_DOWN=0.08F;     // USB abgezogen
  constexpr float CHARGER_MIN=4.225F;  // so hoch liegt ein Akku unter Last nie
  constexpr float NO_CELL_MIN=4.12F,NO_CELL_MAX=4.235F;       // Regler ohne Akku
  constexpr float FULL_JUMP_DOWN=0.05F;  // voller Akku: Kabel abgezogen
  constexpr float FULL_PEAK_MIN=4.20F;   // darunter endet kein Ladevorgang
  constexpr float FULL_DROP=0.018F;      // Regler abgeschaltet, gemessen 0,028 V
  constexpr float FULL_RISE=0.018F;      // Regler lädt nach
  constexpr float FULL_SINK=0.035F;      // in einer Stunde: Akku wird entladen
  constexpr float FULL_LOW=0.025F,BOUNCE=0.025F;
  constexpr int FULL_MINUTES=5;
  constexpr float RIPPLE_NO_CELL=0.013F,RIPPLE_CALM=0.010F;

  // Übersteht einen Neustart, aber keinen Stromausfall.
  struct Saved { uint32_t magic;uint32_t state;float volt,level; };
  constexpr uint32_t MAGIC=0x43484732;
  RTC_NOINIT_ATTR Saved saved;

  ChargeDetector detector;
  std::atomic<PowerState> current{PowerState::Unknown};
}

void ChargeDetector::push(float mean,float square) {
  for(int i=N-1;i>0;i--) { mean_[i]=mean_[i-1];square_[i]=square_[i-1]; }
  mean_[0]=mean;square_[0]=square;
  if(count_<N)count_++;
}
void ChargeDetector::restore(PowerState state,float volt,float level) {
  enter(state,level);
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
  const PowerState before=state_;
  evaluate();
  if(state_!=before) { enter(state_,0);return; }
  minuteSum_+=mean;
  if(++seconds_<60)return;
  const float minute=minuteSum_/seconds_+4.0F;
  minuteSum_=0;seconds_=0;
  evaluateMinute(minute);
}
void ChargeDetector::enter(PowerState state,float level) {
  state_=state;level_=level;
  minuteSum_=0;seconds_=changed_=age_=0;
}
void ChargeDetector::evaluateMinute(float mean) {
  if(state_==PowerState::Charging) {
    level_=max(level_,mean);
    changed_=level_>FULL_PEAK_MIN && level_-mean>FULL_DROP?changed_+1:0;
    if(changed_>=FULL_MINUTES) { enter(PowerState::Full,mean);return; }
    // Beim Laden steigt die Spannung. Sinkt sie weit unter dem Ladeende, läuft
    // die Waage in Wahrheit auf Akku.
    age_=level_<=FULL_PEAK_MIN && level_-mean>FULL_DROP?age_+1:0;
    if(age_>=3)enter(PowerState::Battery,0);
  } else if(state_==PowerState::Full) {
    if(level_<=0)level_=mean;
    if(level_-mean>FULL_SINK) { enter(PowerState::Battery,0);return; }
    changed_=mean-level_>FULL_RISE?changed_+1:0;
    if(changed_>=2) { enter(PowerState::Charging,mean);return; }
    // Ein ruhender voller Akku sinkt über Tage. Das ist kein Entladen.
    if(++age_>=60 && !changed_) { age_=0;level_=mean; }
  }
}
void ChargeDetector::evaluate() {
  float low=mean_[0],high=mean_[0],average=0,within=0;
  for(int i=0;i<count_;i++) { low=min(low,mean_[i]);high=max(high,mean_[i]);average+=mean_[i]/count_;within+=square_[i]/count_; }
  float between=0;
  for(int i=0;i<count_;i++)between+=(mean_[i]-average)*(mean_[i]-average)/count_;
  const float ripple=sqrtf(within+between);
  const bool full=count_>=N;

  // Nach dem Abziehen bleibt die Spannung unten. Ohne Akku springt sie immer
  // wieder hoch.
  bool bouncing=false;
  for(int i=0;i<count_;i++)for(int j=i+1;j<count_;j++)bouncing=bouncing || mean_[i]-mean_[j]>BOUNCE;
  if(full && state_==PowerState::Full && level_>0 && !bouncing && high<level_-FULL_LOW) {
    state_=PowerState::Battery;
    return;
  }

  // Ohne Akku schwankt der Regler. Ein voller Akku im Betrieb kann ähnlich
  // aussehen, deshalb muss vorher das Anstecken erkannt worden sein.
  if(full && bouncing && state_!=PowerState::Battery && low>NO_CELL_MIN && high<NO_CELL_MAX && ripple>RIPPLE_NO_CELL) {
    state_=PowerState::NoBattery;
    return;
  }
  // Direkt nach dem Ladeende liegt auch ein voller Akku knapp an dieser Grenze.
  if(state_!=PowerState::Full && count_>=4 && min(min(mean_[0],mean_[1]),min(mean_[2],mean_[3]))>CHARGER_MIN) {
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
    if(before-max(mean_[0],max(mean_[1],mean_[2]))>(state_==PowerState::Full?FULL_JUMP_DOWN:JUMP_DOWN)) {
      // Ohne Akku hält nur USB die Waage am Laufen. Fällt die Spannung dann,
      // wurde der Akku zugeschaltet und nicht das Kabel abgezogen.
      state_=state_==PowerState::NoBattery?PowerState::Charging:PowerState::Battery;
      count_=2;
      return;
    }
  }
  if(!full)return;
  if(state_==PowerState::NoBattery && ripple<RIPPLE_CALM)state_=PowerState::Charging;
  // So tief regelt der Laderegler ohne Akku nie.
  if((state_==PowerState::Unknown || state_==PowerState::NoBattery) && high<4.10F)state_=PowerState::Battery;
}

void chargingBegin() {
  if(saved.magic==MAGIC && esp_reset_reason()!=ESP_RST_POWERON && saved.state<=uint32_t(PowerState::Full) && saved.volt>2.5F && saved.volt<4.6F)
    detector.restore(PowerState(saved.state),saved.volt,saved.level);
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
  if(detector.mean()>0)saved={MAGIC,uint32_t(now),detector.mean(),detector.level()};
}
PowerState powerState() { return current.load(); }
