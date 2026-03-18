#pragma once

#include <Arduino.h>
#include <FastAccelStepper.h>
#include <Preferences.h>

#include "AppTypes.h"
#include "ILoopService.h"
#include "Logger.h"

class PendulumController {
 public:
  PendulumController(const HardwarePins &pins, RingLogger &logger);

  bool begin();
  bool home();
  void loop();

  void setLoopService(ILoopService *loopService) {
    loopService_ = loopService;
  }
  void setEthernetConnected(bool connected) {
    telemetry_.ethConnected = connected;
  }
  void setWifiApReady(bool ready) {
    telemetry_.wifiApReady = ready;
  }

  void requestHome() {
    commandHomeRequested_ = true;
  }
  void requestForceAssist() {
    commandForceAssist_ = true;
  }
  void requestStop() {
    commandStopRequested_ = true;
  }

  const RuntimeConfig &config() const {
    return config_;
  }
  const Telemetry &telemetry() const {
    return telemetry_;
  }
  void updateConfig(const RuntimeConfig &config);

  String buildStateJson(const String &ethIp, const String &apIp);
  String buildConfigJson() const;

 private:
  struct SwingTracker {
    uint32_t lastEventUs = 0;
    uint32_t prevEventUs = 0;
    uint32_t estimatedPeriodUs = 1000000;
    uint32_t estimatedWindowUs = 0;
    uint32_t nextBottomLeftUs = 0;
    uint32_t lastExpectedGapUs = 0;
    uint8_t stableCycles = 0;
    bool lastEventWasB = false;
  };

  struct PendulumSensorTracker {
    bool initialized = false;
    bool rawActive = false;
    bool stableActive = false;
    bool pulseActive = false;
    bool acceptedActive = false;
    uint32_t rawChangedUs = 0;
    uint32_t activeStartedUs = 0;
    uint32_t acceptedChangedUs = 0;
  };

  bool configurePinsAndStepper();
  void loadConfig();
  void saveConfig();
  void resetPendulumSensorTracker();

  bool pendulumSensorIsActive() const;
  bool homeSensorIsActive() const;
  void clearSwingTracking();
  void setFault(const String &message);

  bool waitForMotionComplete(uint32_t timeoutMs);
  bool runRelativeMoveBlocking(int32_t steps, uint32_t speedHz, uint32_t acceleration);
  void normalizeMotorPosition();

  static float solvePeakSpeedForMove(uint32_t steps, float durationSeconds, float acceleration);

  void pollPendulumSensor();
  void handleStablePendulumStateChange(bool active, uint32_t timestampUs);
  uint32_t minimumWideEdgeSegmentUs() const;
  void notePulse(uint32_t timestampUs);
  void registerStableCycle(uint32_t candidatePeriodUs);
  void markTrackingLockedIfReady();
  void beginAssistRecovery();
  void handlePulseA(uint32_t timestampUs);
  void handlePulseB(uint32_t timestampUs, uint32_t deltaUs);
  void updateSwingTelemetry();

  void checkForMissedPulse();
  void checkForTrackingLoss();
  void updateAssistState();
  void handleControlCommands();
  uint32_t trackingLossTimeoutUs() const;
  void clearAssistState();
  void returnToWaitingForSwing(const char *reason, bool stopMotion);

  void scheduleAssist(const char *reason);
  bool startAssistMove(const char *reason);
  void finishAssistMove();
  void stopMotion();

  HardwarePins pins_;
  RingLogger &logger_;
  ILoopService *loopService_ = nullptr;
  Preferences preferences_;
  FastAccelStepperEngine engine_;
  FastAccelStepper *stepper_ = nullptr;

  RuntimeConfig config_;
  Telemetry telemetry_;
  SwingTracker swing_;
  PendulumSensorTracker pendulumSensor_;

  uint32_t assistScheduledUs_ = 0;
  uint32_t assistExpectedDoneUs_ = 0;
  bool assistOverrunLogged_ = false;
  bool assistRecoveryPending_ = false;
  uint8_t assistRecoveryCycles_ = 0;
  uint32_t lastOutOfRangePeriodLogMs_ = 0;
  uint32_t lastRejectedWideSegmentLogMs_ = 0;
  bool commandHomeRequested_ = false;
  bool commandForceAssist_ = false;
  bool commandStopRequested_ = false;
};
