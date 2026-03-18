#include "PendulumApplication.h"

#include "AppTypes.h"

PendulumApplication::PendulumApplication()
    : controller_(kDefaultHardwarePins, logger_), webInterface_(controller_, logger_) {
  controller_.setLoopService(&webInterface_);
}

void PendulumApplication::begin() {
  Serial.begin(115200);
  delay(200);

  logger_.append("Booting controller for %s", kBoardDisplayName);
  if (!controller_.begin()) {
    return;
  }

  logger_.append("Pendulum input pin=%u, home pin=%u, step pin=%u", kDefaultHardwarePins.pendulumSensor,
                 kDefaultHardwarePins.homeSensor, kDefaultHardwarePins.step);
  logger_.append("Direction pin=%u, enable pin=%u", kDefaultHardwarePins.direction,
                 kDefaultHardwarePins.enable);
  logger_.append("Pendulum capture mode=%s",
                 controller_.config().pendulumCaptureEdges ? "wide_edges" : "pulse_center");

  webInterface_.begin();
  controller_.home();
  logger_.append("Setup complete. Web UI on %s", webInterface_.networkSummary());
}

void PendulumApplication::loop() {
  webInterface_.loop();
  controller_.loop();
  delay(2);
}
