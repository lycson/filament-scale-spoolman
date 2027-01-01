#include "App.h"
#include "TagReader.h"
#include "Spoolman.h"
#include "DisplayMenu.h"
#include "AutoWeigh.h"

namespace {
constexpr uint8_t READER_TRIES=3;
uint8_t readerFailures=0;
}
// Mit dem Grundwert sind Gewicht und sogar das Vorzeichen Zufall.
bool scaleCalibrated() { return !ENABLE_HX711 || hxCalibration!=HX711_CALIBRATION; }
bool nfcGivenUp() { return ENABLE_PN532 && readerFailures>=READER_TRIES; }
void nfcGiveUp() { readerFailures=READER_TRIES; }
void nfcRetry() { if(nfcGivenUp())readerFailures=READER_TRIES-1; }

// Aufrufer hält sensorMutex. Auch bei einer verzögerten loop() darf der
// erste nach NFC festgehaltene ADC-Wert nicht in den Mittelwert gelangen.
void startWeightMeasurements(uint32_t now) {
  sensorTiming.startMeasurements(now);
  hxDiscardPending=true;
}
// Zeitgesteuerter Sensorablauf statt delay(500)/delay(100). Während der
// Beruhigung und zwischen Messungen bleiben Touch und Anzeige bedienbar.
void serviceSensors() {
#ifdef SPOOLMAN_TEST
  if(testSensors())return;
#endif
  SensorLock lock;
  if(!lock)return;

  uint32_t now=millis();
  if(rgbReadActive && uint32_t(now-rgbReadStartedAt)>=180)rgbOff();
  const float requestedFactor=requestedHxCalibration.load();
  if(ENABLE_HX711 && scale.get_scale()!=requestedFactor) {
    scale.set_scale(requestedFactor);
    startWeightMeasurements(now);
    debugPrintln("[HX711] Kalibrierung übernommen, neue Messreihe gestartet");
  }

  // Ein fehlender Leser kostet pro Versuch mehrere Sekunden Stillstand. Nach
  // drei Fehlversuchen nur noch wiegen; nfcRetry() sucht gezielt erneut.
  if(nfcGivenUp() && sensorTiming.pollDue(now)) {
    sensorTiming.pollStarted(now);
    lastScanFinishedAt=now;
    startWeightMeasurements(now);
    return;
  }
  // Liegt nichts auf oder ist der Tag bekannt, bleibt der Leser aus und es wird
  // nur gewogen. Beim Ausrichten folgen zehn Lesungen dicht aufeinander, dann
  // eine Messung: Ein einzelner Versuch pro Sekunde verfehlt eine drehende Rolle.
  static uint8_t burst=0;
  const bool searching=autoWeighWantsScan();
  if(!searching || !nfcReady)burst=0;
  const bool burstDue=burst && uint32_t(now-lastScanFinishedAt)>=80;
  if(!searching && sensorTiming.pollDue(now) && autoWeighControlsReader()) {
    sensorTiming.pollStarted(now);
    startWeightMeasurements(now);
    return;
  }
  if((burstDue || sensorTiming.pollDue(now)) && !nfcGivenUp()) {
    if(burst)--burst;
    else if(searching && nfcReady)burst=9;
    sensorTiming.pollStarted(now);
    debugPrintf("[NFC] Lesezyklus gestartet bei %lu ms\n",(unsigned long)now);
    String id=scanNfc();
    const uint32_t finishedAt=millis();
    lastScannedId=id;
    lastScanFinishedAt=finishedAt;
    scanCompleted=true;
    readerFailures=nfcReady?0:min<int>(readerFailures+1,READER_TRIES);
    // Bei aktivem NFC startet endFieldSession() die Pause erst nach Feld AUS.
    if(ENABLE_HX711 && !ENABLE_PN532)startWeightMeasurements(finishedAt);
    debugPrintf("[NFC] Lesen beendet bei %lu ms; Gewicht in %lu ms\n",
                (unsigned long)finishedAt,(unsigned long)HX711_AFTER_NFC_DELAY_MS);

    bool redraw=false;
    if(id.length())emptyNfcReads=0;
    else if(nfcReady && activeId.length() && ++emptyNfcReads>=3) {
      activeId="";
      waitForRemoval=false;
      emptyNfcReads=0;
      debugPrintln("[NFC] Drei Leseversuche ohne Daten – aktive Rolle zurückgesetzt");
      redraw=true;
    }
    // Eine Schreibsperre betrifft nur Änderungen, nie die NFC-Auswahl.
    if(id.length()) {
      const bool changed=id!=activeId;
      if(changed)waitForRemoval=false;
      const bool known=findRoll(id)!=nullptr;
      const auto action=TagReader::select(known,inventoryWritable(),tagIdReliable && !waitForRemoval);
      if(changed) {
        activeId=id;
        entryStep=0;
        spoolMenu=false;
        wakeDisplay=true;
        redraw=true;
      }
      // Mit Spoolman entstehen keine Rollen auf der Waage; Zuordnung in der WebUI.
      if(spoolmanMode()) {}
      else if(action==TagReader::Selection::Create || action==TagReader::Selection::Queue) {
        if(!serverMode() || queueNewTag(id)) {
          addUnknownRoll(id);
          redraw=true;
        }
      }
      if(redraw)debugPrintf("[NFC] Tag erkannt: %s (%s)\n",id.c_str(),
          known?"bekannt":findRoll(id)?"neu angelegt":"nur Anzeige");
    }
    if(redraw)draw();
    // Erst im nächsten Schleifendurchlauf den ADC bedienen, nie während NFC.
    return;
  }

  if(!ENABLE_HX711 || !sensorTiming.measuring())return;
  if(!nfcFieldIsOff()) {
    sensorTiming.cancelMeasurements();
    return;
  }
  hxReady=scale.is_ready();
  if(hxDiscardPending && hxReady) {
    (void)scale.read();
    hxDiscardPending=false;
    return;
  }
  if(sensorTiming.settling(now)) {
    // Der HX711 hält einen fertigen Wert bis zum Auslesen fest. Deshalb
    // während der Pause alte/gestörte Wandlungen verwerfen, nicht mitteln.
    // is_ready() verhindert blockierendes Warten auf einen fehlenden Sensor.
    if(hxReady)(void)scale.read();
    return;
  }
  if(!sensorTiming.sampleDue(now))return;
  if(sensorTiming.timedOut(now)) {
    sensorTiming.cancelMeasurements();
    hxReady=false;
    debugPrintln("[HX711] Messreihe abgebrochen: Bereitschaft/Zeitfenster überschritten; letzter Wert bleibt");
    return;
  }
  if(!hxReady)return;

  const long raw=scale.read();
  // Offene Leitung oder Anschlag: kein Messwert.
  if(raw==0 || raw==-1 || raw<=-8388608L || raw>=8388607L) {
    sensorTiming.cancelMeasurements();
    return;
  }
  if(tareRequested.exchange(false) || remoteTareDue(raw)) {
    // Tara aus genau einem frischen Messwert, erst im störungsarmen Fenster.
    scale.set_offset(raw);
    liveWeight=0;
    hxHasSample=true;
    startWeightMeasurements(millis());
    debugPrintln("[HX711] Tara aus einem Messwert gesetzt; Messreihe neu gestartet");
    return;
  }
  const float sample=min(float((double(raw)-scale.get_offset())/scale.get_scale()),
                         SCALE_MAX_WEIGHT_G);
  if(!isfinite(sample)) {
    sensorTiming.cancelMeasurements();
    debugPrintln("[HX711] Ungültiger Messwert verworfen");
    return;
  }
  static double rawSum=0;
  if(!sensorTiming.count())rawSum=0;
  rawSum+=double(raw)-scale.get_offset();
  sensorTiming.recordSample(millis(),sample);
  debugPrintf("[HX711] Messung %u/%u bei %lu ms: %.1f g\n",
              sensorTiming.count(),HX711_AVERAGE_SAMPLES,(unsigned long)millis(),sample);
  if(!sensorTiming.measuring()) {
    // Nur die drei Werte dieses Zyklus veröffentlichen, keine Mischung mit
    // alten Werten oder kurzzeitige Nullwerte zwischen den Messungen.
    liveWeight=sensorTiming.mean();
    lastRawNet=rawSum/HX711_AVERAGE_SAMPLES;
    hxHasSample=true;
    remoteSampleReady();
    debugPrintf("[HX711] Neuer Mittelwert: %.1f g\n",liveWeight);
  }
}
