#include "SensorHardwareTestApplication.h"

namespace {

constexpr uint32_t kProgressIntervalMs = 3000;
constexpr uint32_t kHeartbeatIntervalMs = 1000;

const char *LevelName(bool active) {
  return active ? "ACTIVE" : "INACTIVE";
}

}  // namespace

void SensorHardwareTestApplication::begin() {
  Serial.begin(115200);
  delay(200);

  configurePins();
  printBanner();
  printInstructions();

  updateSensor(pendulum_);
  updateSensor(home_);
  updateSensor(aux12_);
  printProgress();
}

void SensorHardwareTestApplication::loop() {
  updateSensor(pendulum_);
  updateSensor(home_);
  updateSensor(aux12_);

  if (!allMandatorySensorsVerified_ && areMandatorySensorsVerified()) {
    allMandatorySensorsVerified_ = true;
    printFinalSummary();
  }

  const uint32_t now = millis();
  if ((now - lastProgressPrintMs_) >= kProgressIntervalMs) {
    lastProgressPrintMs_ = now;
    printProgress();
  }

  if ((now - lastHeartbeatMs_) >= kHeartbeatIntervalMs) {
    lastHeartbeatMs_ = now;
    Serial.print('.');
  }

  delay(5);
}

void SensorHardwareTestApplication::configurePins() {
  pinMode(pendulum_.pin, INPUT_PULLUP);
  pinMode(home_.pin, INPUT_PULLUP);
  pinMode(aux12_.pin, INPUT_PULLDOWN);
}

bool SensorHardwareTestApplication::readSensorActive(const SensorCheck &sensor) const {
  const int level = digitalRead(sensor.pin);
  return sensor.activeLow ? (level == LOW) : (level == HIGH);
}

void SensorHardwareTestApplication::updateSensor(SensorCheck &sensor) {
  const bool active = readSensorActive(sensor);

  if (!sensor.initialized) {
    sensor.initialized = true;
    sensor.lastActive = active;
    sensor.seenActive = active;
    sensor.seenInactive = !active;
    sensor.lastChangeMs = millis();
    return;
  }

  if (active == sensor.lastActive) {
    return;
  }

  sensor.lastActive = active;
  sensor.lastChangeMs = millis();
  sensor.changeCount++;
  if (active) {
    sensor.seenActive = true;
  } else {
    sensor.seenInactive = true;
  }
  printSensorEvent(sensor, active);
}

bool SensorHardwareTestApplication::isSensorVerified(const SensorCheck &sensor) const {
  return sensor.seenActive && sensor.seenInactive;
}

bool SensorHardwareTestApplication::areMandatorySensorsVerified() const {
  return isSensorVerified(pendulum_) && isSensorVerified(home_);
}

void SensorHardwareTestApplication::printBanner() const {
  Serial.println();
  Serial.printf("=== %s Sensor Hardware Test ===\n", kBoardDisplayName);
  Serial.printf("Pendulum input: GPIO%u (active low)\n", pendulum_.pin);
  Serial.printf("Home input    : GPIO%u (active low)\n", home_.pin);
  Serial.printf("Aux input     : GPIO%u (optional, high-active test)\n", aux12_.pin);
  Serial.println();
}

void SensorHardwareTestApplication::printInstructions() const {
  Serial.println("Manual test procedure:");
  Serial.println("1. Trigger the pendulum sensor by hand and release it.");
  Serial.println("2. Trigger the home sensor by hand and release it.");
  Serial.println("3. Optionally drive GPIO12 high and low to verify that input.");
  Serial.println("4. Watch for ACTIVE/INACTIVE transitions and final PASS output.");
  Serial.println();
  Serial.println("Notes:");
  Serial.println("- Pendulum and home are configured as INPUT_PULLUP, so active low is expected.");
  Serial.println("- GPIO12 uses INPUT_PULLDOWN here. Do not permanently pull it high during reset.");
  Serial.println();
}

void SensorHardwareTestApplication::printSensorEvent(const SensorCheck &sensor, bool active) const {
  Serial.printf("\n[%10lu ms] %-8s GPIO%-2u -> %s (changes=%lu)\n", static_cast<unsigned long>(millis()),
                sensor.name, sensor.pin, LevelName(active), static_cast<unsigned long>(sensor.changeCount));
  if (isSensorVerified(sensor)) {
    Serial.printf("[%10lu ms] %-8s verified\n", static_cast<unsigned long>(millis()), sensor.name);
  }
}

void SensorHardwareTestApplication::printSensorSummary(const SensorCheck &sensor) const {
  Serial.printf("%-8s GPIO%-2u state=%-8s seenActive=%s seenInactive=%s changes=%lu %s\n", sensor.name,
                sensor.pin, LevelName(sensor.lastActive), sensor.seenActive ? "yes" : "no",
                sensor.seenInactive ? "yes" : "no", static_cast<unsigned long>(sensor.changeCount),
                isSensorVerified(sensor) ? "[OK]" : (sensor.optional ? "[OPTIONAL]" : "[WAITING]"));
}

void SensorHardwareTestApplication::printProgress() const {
  Serial.println();
  Serial.println("--- Sensor Status ---");
  printSensorSummary(pendulum_);
  printSensorSummary(home_);
  printSensorSummary(aux12_);
  if (!allMandatorySensorsVerified_) {
    Serial.println("Result: waiting for manual sensor toggles on pendulum and home inputs.");
  }
  Serial.println();
}

void SensorHardwareTestApplication::printFinalSummary() {
  Serial.println();
  Serial.println("=== SENSOR TEST PASS ===");
  Serial.println("Mandatory inputs were seen ACTIVE and INACTIVE at least once.");
  printSensorSummary(pendulum_);
  printSensorSummary(home_);
  printSensorSummary(aux12_);
  Serial.println();
  Serial.println(
      "You can leave this firmware running for further observation or flash the main controller firmware "
      "again.");
  Serial.println();
}
