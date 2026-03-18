#pragma once

#include <Arduino.h>

#include "AppTypes.h"

class SensorHardwareTestApplication {
 public:
  void begin();
  void loop();

 private:
  struct SensorCheck {
    const char *name;
    uint8_t pin;
    bool activeLow;
    bool optional;
    bool initialized = false;
    bool lastActive = false;
    bool seenActive = false;
    bool seenInactive = false;
    uint32_t changeCount = 0;
    uint32_t lastChangeMs = 0;

    SensorCheck(const char *sensorName, uint8_t sensorPin, bool sensorActiveLow, bool sensorOptional)
        : name(sensorName), pin(sensorPin), activeLow(sensorActiveLow), optional(sensorOptional) {}
  };

  void configurePins();
  void printBanner() const;
  void printInstructions() const;
  void printProgress() const;
  void printSensorEvent(const SensorCheck &sensor, bool active) const;
  void printSensorSummary(const SensorCheck &sensor) const;
  void printFinalSummary();

  bool readSensorActive(const SensorCheck &sensor) const;
  void updateSensor(SensorCheck &sensor);
  bool isSensorVerified(const SensorCheck &sensor) const;
  bool areMandatorySensorsVerified() const;

  SensorCheck pendulum_{"Pendulum", kDefaultHardwarePins.pendulumSensor, true, false};
  SensorCheck home_{"Home", kDefaultHardwarePins.homeSensor, true, false};
  SensorCheck aux12_{"Aux12", 12, false, true};

  bool allMandatorySensorsVerified_ = false;
  uint32_t lastProgressPrintMs_ = 0;
  uint32_t lastHeartbeatMs_ = 0;
};
