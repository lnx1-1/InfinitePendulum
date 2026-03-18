#include "PendulumController.h"

#include <cmath>

#include "JsonUtils.h"

namespace {

template <typename T>
T ClampAtLeast(T value, T minimum) {
  return value < minimum ? minimum : value;
}

bool TimeReached(uint32_t now, uint32_t target) {
  return static_cast<int32_t>(now - target) >= 0;
}

}  // namespace

PendulumController::PendulumController(const HardwarePins &pins, RingLogger &logger)
    : pins_(pins), logger_(logger) {}

bool PendulumController::begin() {
  pinMode(pins_.pendulumSensor, INPUT_PULLUP);
  pinMode(pins_.homeSensor, INPUT_PULLUP);

  loadConfig();
  resetPendulumSensorTracker();

  if (!configurePinsAndStepper()) {
    return false;
  }
  return true;
}

bool PendulumController::configurePinsAndStepper() {
  engine_.init();
  stepper_ = engine_.stepperConnectToPin(pins_.step);
  if (stepper_ == nullptr) {
    setFault("Failed to connect step pin");
    return false;
  }

  stepper_->setDirectionPin(pins_.direction);
  stepper_->setEnablePin(pins_.enable, pins_.enableActiveLow);
  stepper_->setAutoEnable(false);
  if (!stepper_->enableOutputs()) {
    setFault("Failed to enable stepper outputs");
    return false;
  }
  stepper_->setAcceleration(config_.homingAcceleration);
  stepper_->setSpeedInHz(config_.homingSpeed);
  stepper_->setCurrentPosition(0);
  telemetry_.motorPosition = 0;
  return true;
}

void PendulumController::loadConfig() {
  preferences_.begin("pendulum", false);
  config_.assistDirection = preferences_.getInt("assist_dir", config_.assistDirection);
  config_.homeSearchDirection = preferences_.getInt("home_dir", config_.homeSearchDirection);
  config_.assistPhaseInverted = preferences_.getBool("ast_inv", config_.assistPhaseInverted);
  config_.pendulumCaptureEdges = preferences_.getBool("pend_edge", config_.pendulumCaptureEdges);
  config_.pendulumSensorActiveLow = preferences_.getBool("pend_low", config_.pendulumSensorActiveLow);
  config_.homeSensorActiveLow = preferences_.getBool("home_low", config_.homeSensorActiveLow);
  config_.autoAssistEnabled = preferences_.getBool("auto_ast", config_.autoAssistEnabled);
  config_.pendulumDebounceUs = preferences_.getUInt("pend_db", config_.pendulumDebounceUs);
  config_.swingLockCycles = preferences_.getUInt("lock_cyc", config_.swingLockCycles);
  config_.swingPeriodMinMs = preferences_.getUInt("per_min", config_.swingPeriodMinMs);
  config_.swingPeriodMaxMs = preferences_.getUInt("per_max", config_.swingPeriodMaxMs);
  config_.weakWindowMs = preferences_.getUInt("weak_ms", config_.weakWindowMs);
  config_.missedPulseSlackMs = preferences_.getUInt("miss_ms", config_.missedPulseSlackMs);
  config_.trackingLossResetMs = preferences_.getUInt("lost_ms", config_.trackingLossResetMs);
  config_.scheduleGuardMs = preferences_.getUInt("guard_ms", config_.scheduleGuardMs);
  config_.assistAcceleration = preferences_.getUInt("ast_acc", config_.assistAcceleration);
  config_.assistMaxSpeed = preferences_.getUInt("ast_spd", config_.assistMaxSpeed);
  config_.homingSpeed = preferences_.getUInt("home_spd", config_.homingSpeed);
  config_.homingCreepSpeed = preferences_.getUInt("home_crp", config_.homingCreepSpeed);
  config_.homingAcceleration = preferences_.getUInt("home_acc", config_.homingAcceleration);
  config_.homingBackoffSteps = preferences_.getUInt("home_bak", config_.homingBackoffSteps);
  config_.homingChunkSteps = preferences_.getUInt("home_chk", config_.homingChunkSteps);
  config_.homingSearchLimitSteps = preferences_.getUInt("home_lim", config_.homingSearchLimitSteps);

  if (!preferences_.isKey("per_min")) {
    config_.swingPeriodMinMs = 500;
  }
  if (!preferences_.isKey("per_max")) {
    config_.swingPeriodMaxMs = 2600;
  }
}

void PendulumController::saveConfig() {
  preferences_.putInt("assist_dir", config_.assistDirection);
  preferences_.putInt("home_dir", config_.homeSearchDirection);
  preferences_.putBool("ast_inv", config_.assistPhaseInverted);
  preferences_.putBool("pend_edge", config_.pendulumCaptureEdges);
  preferences_.putBool("pend_low", config_.pendulumSensorActiveLow);
  preferences_.putBool("home_low", config_.homeSensorActiveLow);
  preferences_.putBool("auto_ast", config_.autoAssistEnabled);
  preferences_.putUInt("pend_db", config_.pendulumDebounceUs);
  preferences_.putUInt("lock_cyc", config_.swingLockCycles);
  preferences_.putUInt("per_min", config_.swingPeriodMinMs);
  preferences_.putUInt("per_max", config_.swingPeriodMaxMs);
  preferences_.putUInt("weak_ms", config_.weakWindowMs);
  preferences_.putUInt("miss_ms", config_.missedPulseSlackMs);
  preferences_.putUInt("lost_ms", config_.trackingLossResetMs);
  preferences_.putUInt("guard_ms", config_.scheduleGuardMs);
  preferences_.putUInt("ast_acc", config_.assistAcceleration);
  preferences_.putUInt("ast_spd", config_.assistMaxSpeed);
  preferences_.putUInt("home_spd", config_.homingSpeed);
  preferences_.putUInt("home_crp", config_.homingCreepSpeed);
  preferences_.putUInt("home_acc", config_.homingAcceleration);
  preferences_.putUInt("home_bak", config_.homingBackoffSteps);
  preferences_.putUInt("home_chk", config_.homingChunkSteps);
  preferences_.putUInt("home_lim", config_.homingSearchLimitSteps);
}

void PendulumController::updateConfig(const RuntimeConfig &config) {
  config_ = config;
  resetPendulumSensorTracker();
  saveConfig();
  logger_.append("Configuration updated from web");
}

void PendulumController::resetPendulumSensorTracker() {
  pendulumSensor_ = PendulumSensorTracker{};
  const uint32_t now = micros();
  const bool active = pendulumSensorIsActive();
  pendulumSensor_.initialized = true;
  pendulumSensor_.rawActive = active;
  pendulumSensor_.stableActive = active;
  pendulumSensor_.pulseActive = !config_.pendulumCaptureEdges && active;
  pendulumSensor_.acceptedActive = active;
  pendulumSensor_.rawChangedUs = now;
  pendulumSensor_.activeStartedUs = now;
  pendulumSensor_.acceptedChangedUs = now;
}

bool PendulumController::pendulumSensorIsActive() const {
  const int level = digitalRead(pins_.pendulumSensor);
  return config_.pendulumSensorActiveLow ? (level == LOW) : (level == HIGH);
}

bool PendulumController::homeSensorIsActive() const {
  const int level = digitalRead(pins_.homeSensor);
  return config_.homeSensorActiveLow ? (level == LOW) : (level == HIGH);
}

void PendulumController::clearSwingTracking() {
  swing_ = SwingTracker{};
  telemetry_.trackingLocked = false;
  telemetry_.estimatedPeriodMs = 0;
  telemetry_.estimatedWindowMs = 0;
  telemetry_.stableCycles = 0;
  telemetry_.nextBottomLeftMs = 0;
}

void PendulumController::clearAssistState() {
  telemetry_.assistActive = false;
  telemetry_.assistScheduled = false;
  telemetry_.assistTargetMs = 0;
  assistScheduledUs_ = 0;
  assistExpectedDoneUs_ = 0;
  assistOverrunLogged_ = false;
}

void PendulumController::beginAssistRecovery() {
  assistRecoveryPending_ = true;
  assistRecoveryCycles_ = 0;
}

void PendulumController::pollPendulumSensor() {
  const uint32_t now = micros();
  const bool active = pendulumSensorIsActive();

  if (!pendulumSensor_.initialized) {
    resetPendulumSensorTracker();
    return;
  }

  if (active != pendulumSensor_.rawActive) {
    pendulumSensor_.rawActive = active;
    pendulumSensor_.rawChangedUs = now;
  }

  if (pendulumSensor_.rawActive == pendulumSensor_.stableActive) {
    return;
  }

  if ((now - pendulumSensor_.rawChangedUs) < config_.pendulumDebounceUs) {
    return;
  }

  pendulumSensor_.stableActive = pendulumSensor_.rawActive;
  handleStablePendulumStateChange(pendulumSensor_.stableActive, now);
}

void PendulumController::handleStablePendulumStateChange(bool active, uint32_t timestampUs) {
  if (config_.pendulumCaptureEdges) {
    if (active == pendulumSensor_.acceptedActive) {
      return;
    }

    const uint32_t segmentUs = timestampUs - pendulumSensor_.acceptedChangedUs;
    const uint32_t minSegmentUs = minimumWideEdgeSegmentUs();
    if (segmentUs < minSegmentUs) {
      const uint32_t nowMs = millis();
      if ((nowMs - lastRejectedWideSegmentLogMs_) >= 1500U) {
        lastRejectedWideSegmentLogMs_ = nowMs;
        logger_.append("Rejected short wide-edge segment %lu ms (min %lu ms)",
                       static_cast<unsigned long>(segmentUs / 1000U),
                       static_cast<unsigned long>(minSegmentUs / 1000U));
      }
      return;
    }

    pendulumSensor_.acceptedActive = active;
    pendulumSensor_.acceptedChangedUs = timestampUs;
    notePulse(timestampUs);
    return;
  }

  if (active) {
    pendulumSensor_.pulseActive = true;
    pendulumSensor_.activeStartedUs = timestampUs;
    return;
  }

  if (!pendulumSensor_.pulseActive) {
    return;
  }

  pendulumSensor_.pulseActive = false;
  const uint32_t center =
      pendulumSensor_.activeStartedUs + ((timestampUs - pendulumSensor_.activeStartedUs) / 2U);
  notePulse(center);
}

uint32_t PendulumController::minimumWideEdgeSegmentUs() const {
  uint32_t minSegmentUs = ClampAtLeast(config_.pendulumDebounceUs * 4U, 10000U);

  if (!telemetry_.trackingLocked || swing_.estimatedPeriodUs == 0) {
    return minSegmentUs;
  }

  uint32_t shorterExpectedSegmentUs = swing_.estimatedPeriodUs / 2U;
  if (swing_.estimatedWindowUs > 0 && swing_.estimatedWindowUs < shorterExpectedSegmentUs) {
    shorterExpectedSegmentUs = swing_.estimatedWindowUs;
  }

  const uint32_t complementarySegmentUs = swing_.estimatedPeriodUs - swing_.estimatedWindowUs;
  if (swing_.estimatedWindowUs > 0 && complementarySegmentUs > 0 &&
      complementarySegmentUs < shorterExpectedSegmentUs) {
    shorterExpectedSegmentUs = complementarySegmentUs;
  }

  const uint32_t dynamicMinimumUs = shorterExpectedSegmentUs / 6U;
  if (dynamicMinimumUs > minSegmentUs) {
    minSegmentUs = dynamicMinimumUs;
  }
  return minSegmentUs;
}

void PendulumController::returnToWaitingForSwing(const char *reason, bool stopMotion) {
  if (stepper_ != nullptr && stopMotion && stepper_->isRunning()) {
    stepper_->forceStop();
  }
  if (stopMotion) {
    normalizeMotorPosition();
  }

  clearAssistState();
  assistRecoveryPending_ = false;
  assistRecoveryCycles_ = 0;
  clearSwingTracking();
  telemetry_.state = ControllerState::WaitingForSwing;
  telemetry_.lastEvent = reason;
  logger_.append("Waiting for swing: %s", reason);
}

void PendulumController::setFault(const String &message) {
  telemetry_.state = ControllerState::Fault;
  telemetry_.lastFault = message;
  logger_.append("FAULT: %s", message.c_str());
}

bool PendulumController::waitForMotionComplete(uint32_t timeoutMs) {
  const uint32_t start = millis();
  while (stepper_ != nullptr && stepper_->isRunning()) {
    if (loopService_ != nullptr) {
      loopService_->service();
    }
    delay(1);
    if ((millis() - start) > timeoutMs) {
      return false;
    }
  }
  return true;
}

bool PendulumController::runRelativeMoveBlocking(int32_t steps, uint32_t speedHz, uint32_t acceleration) {
  if (stepper_ == nullptr) {
    return false;
  }

  stepper_->setAcceleration(acceleration);
  stepper_->setSpeedInHz(speedHz);
  const MoveResultCode result = stepper_->move(steps);
  if (!moveIsOk(result)) {
    logger_.append("move request rejected, steps=%ld, reason=%s", static_cast<long>(steps), toString(result));
    return false;
  }

  telemetry_.lastMoveSteps = steps;
  telemetry_.lastMoveSpeed = static_cast<int32_t>(speedHz);
  telemetry_.lastMoveAccel = acceleration;
  return waitForMotionComplete(20000);
}

void PendulumController::normalizeMotorPosition() {
  if (stepper_ == nullptr) {
    return;
  }

  int32_t normalized = stepper_->getCurrentPosition() % config_.stepsPerRev;
  if (normalized < 0) {
    normalized += config_.stepsPerRev;
  }
  stepper_->setCurrentPosition(normalized);
  telemetry_.motorPosition = normalized;
}

bool PendulumController::home() {
  if (stepper_ == nullptr) {
    setFault("Stepper not available");
    return false;
  }

  logger_.append("Homing started");
  telemetry_.state = ControllerState::Homing;
  telemetry_.lastEvent = "homing";
  clearSwingTracking();
  clearAssistState();

  if (homeSensorIsActive()) {
    logger_.append("Home sensor active at start, backing off");
    if (!runRelativeMoveBlocking(
            -config_.homeSearchDirection * static_cast<int32_t>(config_.homingBackoffSteps),
            config_.homingSpeed, config_.homingAcceleration)) {
      setFault("Failed to back off home sensor");
      return false;
    }
  }

  int32_t searchedSteps = 0;
  while (!homeSensorIsActive() && searchedSteps < static_cast<int32_t>(config_.homingSearchLimitSteps)) {
    if (!runRelativeMoveBlocking(config_.homeSearchDirection * static_cast<int32_t>(config_.homingChunkSteps),
                                 config_.homingSpeed, config_.homingAcceleration)) {
      setFault("Homing seek failed");
      return false;
    }
    searchedSteps += static_cast<int32_t>(config_.homingChunkSteps);
  }

  if (!homeSensorIsActive()) {
    setFault("Home sensor not found");
    return false;
  }

  logger_.append("Home sensor detected after %ld steps", static_cast<long>(searchedSteps));

  if (!runRelativeMoveBlocking(
          -config_.homeSearchDirection * static_cast<int32_t>(config_.homingBackoffSteps),
          config_.homingSpeed, config_.homingAcceleration)) {
    setFault("Failed to back off for homing creep");
    return false;
  }

  int32_t creepSteps = 0;
  while (!homeSensorIsActive() && creepSteps < static_cast<int32_t>(config_.homingBackoffSteps * 4U)) {
    if (!runRelativeMoveBlocking(config_.homeSearchDirection, config_.homingCreepSpeed,
                                 config_.homingAcceleration)) {
      setFault("Failed during homing creep");
      return false;
    }
    ++creepSteps;
  }

  if (!homeSensorIsActive()) {
    setFault("Home sensor lost during creep");
    return false;
  }

  stepper_->forceStop();
  stepper_->setCurrentPosition(0);
  telemetry_.motorPosition = 0;
  ++telemetry_.homeCount;
  telemetry_.state = ControllerState::WaitingForSwing;
  telemetry_.lastEvent = "homed";
  logger_.append("Homing complete, zero set");
  return true;
}

float PendulumController::solvePeakSpeedForMove(uint32_t steps, float durationSeconds, float acceleration) {
  if (steps == 0 || durationSeconds <= 0.0f || acceleration <= 0.0f) {
    return 0.0f;
  }

  const float discriminant =
      (acceleration * acceleration * durationSeconds * durationSeconds) - (4.0f * acceleration * steps);
  if (discriminant < 0.0f) {
    return 0.0f;
  }

  return 0.5f * (acceleration * durationSeconds - sqrtf(discriminant));
}

bool PendulumController::startAssistMove(const char *reason) {
  if (stepper_ == nullptr) {
    setFault("Cannot start assist, stepper missing");
    return false;
  }

  const uint32_t periodUs = swing_.estimatedPeriodUs;
  if (periodUs == 0) {
    setFault("Cannot start assist without period");
    return false;
  }

  const uint32_t steps = static_cast<uint32_t>(abs(config_.stepsPerRev));
  const float durationSeconds = static_cast<float>(periodUs) / 1000000.0f;
  float peakSpeed =
      solvePeakSpeedForMove(steps, durationSeconds, static_cast<float>(config_.assistAcceleration));
  if (peakSpeed <= 0.0f) {
    peakSpeed = static_cast<float>(steps) / durationSeconds;
  }
  if (peakSpeed > static_cast<float>(config_.assistMaxSpeed)) {
    setFault("Assist speed exceeds configured limit");
    return false;
  }

  const int32_t relativeSteps = config_.assistDirection * config_.stepsPerRev;
  stepper_->setAcceleration(config_.assistAcceleration);
  stepper_->setSpeedInHz(static_cast<uint32_t>(lroundf(peakSpeed)));

  const MoveResultCode result = stepper_->move(relativeSteps);
  if (!moveIsOk(result)) {
    setFault(String("Assist move rejected: ") + toString(result));
    return false;
  }

  telemetry_.state = ControllerState::Assisting;
  telemetry_.assistActive = true;
  telemetry_.assistScheduled = false;
  telemetry_.lastAssistStartMs = millis();
  telemetry_.lastMoveSteps = relativeSteps;
  telemetry_.lastMoveSpeed = static_cast<int32_t>(lroundf(peakSpeed));
  telemetry_.lastMoveAccel = config_.assistAcceleration;
  telemetry_.lastEvent = "assist_started";
  ++telemetry_.assistCount;
  assistExpectedDoneUs_ = micros() + periodUs;
  assistOverrunLogged_ = false;

  logger_.append("Assist started (%s), steps=%ld, speed=%ld Hz, accel=%lu, period=%lu ms", reason,
                 static_cast<long>(relativeSteps), static_cast<long>(lroundf(peakSpeed)),
                 static_cast<unsigned long>(config_.assistAcceleration),
                 static_cast<unsigned long>(periodUs / 1000U));
  return true;
}

void PendulumController::scheduleAssist(const char *reason) {
  if (!config_.autoAssistEnabled || !telemetry_.trackingLocked) {
    return;
  }
  if (telemetry_.assistActive || telemetry_.assistScheduled || stepper_ == nullptr || stepper_->isRunning()) {
    return;
  }
  if (assistRecoveryPending_ && assistRecoveryCycles_ < config_.swingLockCycles) {
    return;
  }

  uint32_t targetUs = swing_.nextBottomLeftUs;
  if (targetUs == 0) {
    targetUs = micros() + (swing_.estimatedPeriodUs / 2U);
  }
  if (config_.assistPhaseInverted) {
    targetUs += (swing_.estimatedPeriodUs / 2U);
  }

  const uint32_t guardUs = config_.scheduleGuardMs * 1000UL;
  while (static_cast<int32_t>(targetUs - micros()) < static_cast<int32_t>(guardUs)) {
    targetUs += swing_.estimatedPeriodUs;
  }

  assistScheduledUs_ = targetUs;
  telemetry_.assistScheduled = true;
  telemetry_.assistTargetMs = millis() + ((targetUs - micros()) / 1000U);
  telemetry_.state = ControllerState::AssistScheduled;
  telemetry_.lastEvent = "assist_scheduled";
  logger_.append("Assist scheduled (%s) in %lu ms", reason,
                 static_cast<unsigned long>((targetUs - micros()) / 1000U));
}

void PendulumController::registerStableCycle(uint32_t candidatePeriodUs) {
  if (swing_.stableCycles == 0) {
    swing_.estimatedPeriodUs = candidatePeriodUs;
    swing_.stableCycles = 1;
    if (assistRecoveryPending_ && assistRecoveryCycles_ < 255) {
      ++assistRecoveryCycles_;
      if (assistRecoveryCycles_ >= config_.swingLockCycles) {
        assistRecoveryPending_ = false;
        logger_.append("Post-assist recovery complete after %u cycles",
                       static_cast<unsigned>(assistRecoveryCycles_));
      }
    }
    return;
  }

  const uint32_t diff = candidatePeriodUs > swing_.estimatedPeriodUs
                            ? (candidatePeriodUs - swing_.estimatedPeriodUs)
                            : (swing_.estimatedPeriodUs - candidatePeriodUs);
  if (diff < (swing_.estimatedPeriodUs / 5U)) {
    swing_.estimatedPeriodUs =
        static_cast<uint32_t>((swing_.estimatedPeriodUs * 4ULL + candidatePeriodUs) / 5ULL);
    if (swing_.stableCycles < 255) {
      ++swing_.stableCycles;
    }
    if (assistRecoveryPending_ && assistRecoveryCycles_ < 255) {
      ++assistRecoveryCycles_;
      if (assistRecoveryCycles_ >= config_.swingLockCycles) {
        assistRecoveryPending_ = false;
        logger_.append("Post-assist recovery complete after %u cycles",
                       static_cast<unsigned>(assistRecoveryCycles_));
      }
    }
    return;
  }

  logger_.append("Swing lock reset, irregular period=%lu ms",
                 static_cast<unsigned long>(candidatePeriodUs / 1000U));
  swing_.estimatedPeriodUs = candidatePeriodUs;
  swing_.stableCycles = 1;
  swing_.estimatedWindowUs = 0;
  swing_.nextBottomLeftUs = 0;
  telemetry_.trackingLocked = false;
}

void PendulumController::markTrackingLockedIfReady() {
  if (swing_.stableCycles < config_.swingLockCycles) {
    return;
  }
  if (!telemetry_.trackingLocked) {
    logger_.append("Swing tracking locked");
  }
  telemetry_.trackingLocked = true;
  if (!telemetry_.assistActive && !telemetry_.assistScheduled) {
    telemetry_.state = ControllerState::Tracking;
  }
}

void PendulumController::handlePulseB(uint32_t timestampUs, uint32_t deltaUs) {
  if (swing_.estimatedWindowUs == 0) {
    swing_.estimatedWindowUs = deltaUs;
  } else {
    swing_.estimatedWindowUs = static_cast<uint32_t>((swing_.estimatedWindowUs * 3ULL + deltaUs) / 4ULL);
  }

  swing_.lastExpectedGapUs = swing_.estimatedPeriodUs - swing_.estimatedWindowUs;
  swing_.lastEventWasB = true;
  swing_.nextBottomLeftUs =
      timestampUs + ((3U * swing_.estimatedPeriodUs) / 4U) - (swing_.estimatedWindowUs / 2U);

  logger_.append("Pulse B, window=%lu ms, period=%lu ms",
                 static_cast<unsigned long>(swing_.estimatedWindowUs / 1000U),
                 static_cast<unsigned long>(swing_.estimatedPeriodUs / 1000U));

  if ((swing_.estimatedWindowUs / 1000U) < config_.weakWindowMs) {
    scheduleAssist("left window short");
  }
}

void PendulumController::handlePulseA(uint32_t timestampUs) {
  swing_.lastExpectedGapUs =
      (swing_.estimatedWindowUs == 0) ? (swing_.estimatedPeriodUs / 2U) : swing_.estimatedWindowUs;
  swing_.lastEventWasB = false;

  if (swing_.estimatedWindowUs > 0) {
    swing_.nextBottomLeftUs =
        timestampUs + ((3U * swing_.estimatedPeriodUs) / 4U) + (swing_.estimatedWindowUs / 2U);
  }

  logger_.append("Pulse A, period=%lu ms", static_cast<unsigned long>(swing_.estimatedPeriodUs / 1000U));
}

void PendulumController::updateSwingTelemetry() {
  telemetry_.estimatedPeriodMs = swing_.estimatedPeriodUs / 1000U;
  telemetry_.estimatedWindowMs = swing_.estimatedWindowUs / 1000U;
  telemetry_.stableCycles = swing_.stableCycles;
  telemetry_.nextBottomLeftMs = TimeReached(micros(), swing_.nextBottomLeftUs)
                                    ? 0
                                    : millis() + ((swing_.nextBottomLeftUs - micros()) / 1000U);
  telemetry_.lastEvent = swing_.lastEventWasB ? "pulse_b" : "pulse_a";
}

void PendulumController::notePulse(uint32_t timestampUs) {
  const uint32_t nowMs = millis();
  const uint32_t deltaUs = (swing_.lastEventUs == 0) ? 0 : (timestampUs - swing_.lastEventUs);

  ++telemetry_.pulseCount;
  telemetry_.lastPulseMs = nowMs;

  const uint32_t candidatePeriodUs = (swing_.prevEventUs == 0) ? 0 : (timestampUs - swing_.prevEventUs);
  const bool candidateInRange = candidatePeriodUs >= (config_.swingPeriodMinMs * 1000UL) &&
                                candidatePeriodUs <= (config_.swingPeriodMaxMs * 1000UL);

  if (candidatePeriodUs > 0 && !candidateInRange) {
    if ((nowMs - lastOutOfRangePeriodLogMs_) >= 1500U) {
      lastOutOfRangePeriodLogMs_ = nowMs;
      logger_.append("Pendulum period %lu ms outside configured range %lu..%lu ms",
                     static_cast<unsigned long>(candidatePeriodUs / 1000U),
                     static_cast<unsigned long>(config_.swingPeriodMinMs),
                     static_cast<unsigned long>(config_.swingPeriodMaxMs));
    }

    clearSwingTracking();
    swing_.lastEventUs = timestampUs;
    telemetry_.lastEvent = "pulse_rejected";
    if (!telemetry_.assistActive && !telemetry_.assistScheduled &&
        telemetry_.state != ControllerState::Homing && telemetry_.state != ControllerState::Fault) {
      telemetry_.state = ControllerState::WaitingForSwing;
    }
    return;
  }

  if (candidateInRange) {
    registerStableCycle(candidatePeriodUs);
  }

  markTrackingLockedIfReady();

  if (deltaUs > 0 && telemetry_.trackingLocked) {
    if (deltaUs < (swing_.estimatedPeriodUs / 2U)) {
      handlePulseB(timestampUs, deltaUs);
    } else {
      handlePulseA(timestampUs);
    }
  }

  swing_.prevEventUs = swing_.lastEventUs;
  swing_.lastEventUs = timestampUs;
  updateSwingTelemetry();
}

void PendulumController::checkForMissedPulse() {
  if (!telemetry_.trackingLocked || swing_.lastEventUs == 0 || telemetry_.assistActive ||
      telemetry_.assistScheduled) {
    return;
  }

  const uint32_t expectedGapUs =
      (swing_.lastExpectedGapUs > 0) ? swing_.lastExpectedGapUs : (swing_.estimatedPeriodUs / 2U);
  const uint32_t timeoutUs = expectedGapUs + (config_.missedPulseSlackMs * 1000UL);
  if ((micros() - swing_.lastEventUs) > timeoutUs) {
    scheduleAssist("missed pulse timeout");
  }
}

uint32_t PendulumController::trackingLossTimeoutUs() const {
  const uint32_t configuredUs = ClampAtLeast(config_.trackingLossResetMs, 1000U) * 1000UL;
  const uint32_t dynamicUs = (swing_.estimatedPeriodUs > 0)
                                 ? ((2U * swing_.estimatedPeriodUs) + (config_.missedPulseSlackMs * 1000UL))
                                 : 0;
  return configuredUs > dynamicUs ? configuredUs : dynamicUs;
}

void PendulumController::checkForTrackingLoss() {
  if (swing_.lastEventUs == 0) {
    return;
  }

  const uint32_t elapsedUs = micros() - swing_.lastEventUs;
  if (elapsedUs <= trackingLossTimeoutUs()) {
    return;
  }

  const bool motionStillRunning = (stepper_ != nullptr) && stepper_->isRunning();
  const bool shouldReset = telemetry_.trackingLocked || (swing_.stableCycles > 0) ||
                           telemetry_.assistScheduled || telemetry_.assistActive ||
                           (telemetry_.state == ControllerState::Tracking) ||
                           (telemetry_.state == ControllerState::AssistScheduled);
  if (!shouldReset) {
    return;
  }

  returnToWaitingForSwing("tracking_timeout", motionStillRunning || telemetry_.assistActive);
}

void PendulumController::finishAssistMove() {
  beginAssistRecovery();
  telemetry_.assistActive = false;
  telemetry_.assistScheduled = false;
  telemetry_.assistTargetMs = 0;
  assistExpectedDoneUs_ = 0;
  assistOverrunLogged_ = false;
  telemetry_.state = telemetry_.trackingLocked ? ControllerState::Tracking : ControllerState::WaitingForSwing;
  telemetry_.lastEvent = "assist_done";
  normalizeMotorPosition();
  logger_.append("Assist completed, waiting %u cycles before next assist",
                 static_cast<unsigned>(config_.swingLockCycles));
}

void PendulumController::updateAssistState() {
  if (telemetry_.assistScheduled && assistScheduledUs_ != 0 && TimeReached(micros(), assistScheduledUs_)) {
    startAssistMove("scheduled");
    assistScheduledUs_ = 0;
  }

  if (telemetry_.assistActive && stepper_ != nullptr && !stepper_->isRunning()) {
    finishAssistMove();
  }

  if (telemetry_.assistActive && assistExpectedDoneUs_ != 0 &&
      (micros() - assistExpectedDoneUs_) > 300000UL) {
    if (!assistOverrunLogged_) {
      logger_.append("Assist overrun detected, motor still active");
      assistOverrunLogged_ = true;
    }
  }
}

void PendulumController::stopMotion() {
  if (stepper_ == nullptr) {
    return;
  }

  stepper_->forceStop();
  normalizeMotorPosition();
  clearAssistState();
  assistRecoveryPending_ = false;
  assistRecoveryCycles_ = 0;
  telemetry_.state = telemetry_.trackingLocked ? ControllerState::Tracking : ControllerState::WaitingForSwing;
  logger_.append("Motion stopped by command");
}

void PendulumController::handleControlCommands() {
  if (commandStopRequested_) {
    commandStopRequested_ = false;
    stopMotion();
  }

  if (commandHomeRequested_) {
    commandHomeRequested_ = false;
    home();
  }

  if (commandForceAssist_) {
    commandForceAssist_ = false;
    if (telemetry_.trackingLocked) {
      scheduleAssist("manual force");
    } else {
      logger_.append("Manual assist ignored, swing not locked");
    }
  }
}

void PendulumController::loop() {
  pollPendulumSensor();
  handleControlCommands();
  checkForTrackingLoss();
  checkForMissedPulse();
  updateAssistState();

  if (telemetry_.state == ControllerState::WaitingForSwing && telemetry_.trackingLocked) {
    telemetry_.state = ControllerState::Tracking;
  }

  if (stepper_ != nullptr) {
    telemetry_.motorPosition = stepper_->getCurrentPosition();
  }
}

String PendulumController::buildStateJson(const String &ethIp, const String &apIp) {
  if (stepper_ != nullptr) {
    telemetry_.motorPosition = stepper_->getCurrentPosition();
  }

  String json;
  json.reserve(1024);
  json += '{';
  json += "\"state\":\"";
  json += StateName(telemetry_.state);
  json += "\",\"trackingLocked\":";
  json += telemetry_.trackingLocked ? "true" : "false";
  json += ",\"assistActive\":";
  json += telemetry_.assistActive ? "true" : "false";
  json += ",\"assistScheduled\":";
  json += telemetry_.assistScheduled ? "true" : "false";
  json += ",\"ethConnected\":";
  json += telemetry_.ethConnected ? "true" : "false";
  json += ",\"wifiApReady\":";
  json += telemetry_.wifiApReady ? "true" : "false";
  json += ",\"uptimeMs\":";
  json += String(millis());
  json += ",\"pulseCount\":";
  json += String(telemetry_.pulseCount);
  json += ",\"assistCount\":";
  json += String(telemetry_.assistCount);
  json += ",\"homeCount\":";
  json += String(telemetry_.homeCount);
  json += ",\"lastPulseMs\":";
  json += String(telemetry_.lastPulseMs);
  json += ",\"estimatedPeriodMs\":";
  json += String(telemetry_.estimatedPeriodMs);
  json += ",\"estimatedWindowMs\":";
  json += String(telemetry_.estimatedWindowMs);
  json += ",\"stableCycles\":";
  json += String(telemetry_.stableCycles);
  json += ",\"assistTargetMs\":";
  json += String(telemetry_.assistTargetMs);
  json += ",\"nextBottomLeftMs\":";
  json += String(telemetry_.nextBottomLeftMs);
  json += ",\"motorPosition\":";
  json += String(telemetry_.motorPosition);
  json += ",\"lastMoveSteps\":";
  json += String(telemetry_.lastMoveSteps);
  json += ",\"lastMoveSpeed\":";
  json += String(telemetry_.lastMoveSpeed);
  json += ",\"lastMoveAccel\":";
  json += String(telemetry_.lastMoveAccel);
  json += ",\"pendulumActive\":";
  json += pendulumSensorIsActive() ? "true" : "false";
  json += ",\"homeActive\":";
  json += homeSensorIsActive() ? "true" : "false";
  json += ",\"ethIp\":\"";
  json += ethIp;
  json += "\",\"apIp\":\"";
  json += apIp;
  json += "\",\"lastEvent\":\"";
  json += JsonEscape(telemetry_.lastEvent);
  json += "\",\"lastFault\":\"";
  json += JsonEscape(telemetry_.lastFault);
  json += "\"}";
  return json;
}

String PendulumController::buildConfigJson() const {
  String json;
  json.reserve(768);
  json += '{';
  json += "\"assistDirection\":";
  json += String(config_.assistDirection);
  json += ",\"homeSearchDirection\":";
  json += String(config_.homeSearchDirection);
  json += ",\"assistPhaseInverted\":";
  json += config_.assistPhaseInverted ? "true" : "false";
  json += ",\"pendulumSensorActiveLow\":";
  json += config_.pendulumSensorActiveLow ? "true" : "false";
  json += ",\"homeSensorActiveLow\":";
  json += config_.homeSensorActiveLow ? "true" : "false";
  json += ",\"pendulumCaptureEdges\":";
  json += config_.pendulumCaptureEdges ? "true" : "false";
  json += ",\"autoAssistEnabled\":";
  json += config_.autoAssistEnabled ? "true" : "false";
  json += ",\"pendulumDebounceUs\":";
  json += String(config_.pendulumDebounceUs);
  json += ",\"swingLockCycles\":";
  json += String(config_.swingLockCycles);
  json += ",\"swingPeriodMinMs\":";
  json += String(config_.swingPeriodMinMs);
  json += ",\"swingPeriodMaxMs\":";
  json += String(config_.swingPeriodMaxMs);
  json += ",\"weakWindowMs\":";
  json += String(config_.weakWindowMs);
  json += ",\"missedPulseSlackMs\":";
  json += String(config_.missedPulseSlackMs);
  json += ",\"trackingLossResetMs\":";
  json += String(config_.trackingLossResetMs);
  json += ",\"scheduleGuardMs\":";
  json += String(config_.scheduleGuardMs);
  json += ",\"assistAcceleration\":";
  json += String(config_.assistAcceleration);
  json += ",\"assistMaxSpeed\":";
  json += String(config_.assistMaxSpeed);
  json += ",\"homingSpeed\":";
  json += String(config_.homingSpeed);
  json += ",\"homingCreepSpeed\":";
  json += String(config_.homingCreepSpeed);
  json += ",\"homingAcceleration\":";
  json += String(config_.homingAcceleration);
  json += ",\"homingBackoffSteps\":";
  json += String(config_.homingBackoffSteps);
  json += ",\"homingChunkSteps\":";
  json += String(config_.homingChunkSteps);
  json += ",\"homingSearchLimitSteps\":";
  json += String(config_.homingSearchLimitSteps);
  json += '}';
  return json;
}
