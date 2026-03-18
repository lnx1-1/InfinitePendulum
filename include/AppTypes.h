#pragma once

#include <Arduino.h>

#if !defined(BOARD_PROFILE_WT32_ETH01) && !defined(BOARD_PROFILE_YD_ESP32_S3)
#define BOARD_PROFILE_WT32_ETH01
#endif

struct HardwarePins {
  uint8_t step = 33;
  uint8_t direction = 5;
  uint8_t enable = 17;
  bool enableActiveLow = true;
  uint8_t pendulumSensor = 14;
  uint8_t homeSensor = 4;

  constexpr HardwarePins() = default;
  constexpr HardwarePins(uint8_t stepPin, uint8_t directionPin, uint8_t enablePin, bool enableIsActiveLow,
                         uint8_t pendulumSensorPin, uint8_t homeSensorPin)
      : step(stepPin),
        direction(directionPin),
        enable(enablePin),
        enableActiveLow(enableIsActiveLow),
        pendulumSensor(pendulumSensorPin),
        homeSensor(homeSensorPin) {}
};

#if defined(BOARD_PROFILE_YD_ESP32_S3)
constexpr HardwarePins kDefaultHardwarePins{
    4, 5, 6, true, 7, 15,
};
constexpr bool kHasEthernet = false;
constexpr char kBoardDisplayName[] = "YD-ESP32-23";
#else
constexpr HardwarePins kDefaultHardwarePins{};
constexpr bool kHasEthernet = true;
constexpr char kBoardDisplayName[] = "WT32-ETH01";
#endif

constexpr char kHostname[] = "pendulum-assist";
constexpr char kAccessPointSsid[] = "PendulumAssist";
constexpr char kAccessPointPassword[] = "pendulum123";
constexpr int32_t kDefaultStepsPerRev = 400;

enum class ControllerState : uint8_t {
  Boot,
  Homing,
  WaitingForSwing,
  Tracking,
  AssistScheduled,
  Assisting,
  Fault,
};

inline const char *StateName(ControllerState state) {
  switch (state) {
    case ControllerState::Boot:
      return "boot";
    case ControllerState::Homing:
      return "homing";
    case ControllerState::WaitingForSwing:
      return "waiting_for_swing";
    case ControllerState::Tracking:
      return "tracking";
    case ControllerState::AssistScheduled:
      return "assist_scheduled";
    case ControllerState::Assisting:
      return "assisting";
    case ControllerState::Fault:
      return "fault";
  }
  return "unknown";
}

struct RuntimeConfig {
  int32_t stepsPerRev = kDefaultStepsPerRev;
  int32_t assistDirection = 1;
  int32_t homeSearchDirection = -1;
  bool assistPhaseInverted = false;
  bool pendulumCaptureEdges = false;
  bool pendulumSensorActiveLow = true;
  bool homeSensorActiveLow = true;
  bool autoAssistEnabled = true;
  uint32_t pendulumDebounceUs = 1500;
  uint32_t swingLockCycles = 4;
  uint32_t swingPeriodMinMs = 500;
  uint32_t swingPeriodMaxMs = 2600;
  uint32_t weakWindowMs = 110;
  uint32_t missedPulseSlackMs = 120;
  uint32_t trackingLossResetMs = 3500;
  uint32_t scheduleGuardMs = 50;
  uint32_t assistAcceleration = 4000;
  uint32_t assistMaxSpeed = 2500;
  uint32_t homingSpeed = 250;
  uint32_t homingCreepSpeed = 80;
  uint32_t homingAcceleration = 1200;
  uint32_t homingBackoffSteps = 24;
  uint32_t homingChunkSteps = 20;
  uint32_t homingSearchLimitSteps = 1200;
};

struct Telemetry {
  ControllerState state = ControllerState::Boot;
  bool ethConnected = false;
  bool wifiApReady = false;
  bool trackingLocked = false;
  bool assistActive = false;
  bool assistScheduled = false;
  uint32_t pulseCount = 0;
  uint32_t assistCount = 0;
  uint32_t homeCount = 0;
  uint32_t lastPulseMs = 0;
  uint32_t estimatedPeriodMs = 0;
  uint32_t estimatedWindowMs = 0;
  uint32_t stableCycles = 0;
  uint32_t lastAssistStartMs = 0;
  uint32_t assistTargetMs = 0;
  uint32_t nextBottomLeftMs = 0;
  int32_t motorPosition = 0;
  int32_t lastMoveSteps = 0;
  int32_t lastMoveSpeed = 0;
  uint32_t lastMoveAccel = 0;
  String lastEvent;
  String lastFault;
};
