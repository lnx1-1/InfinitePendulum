#ifdef SENSOR_HARDWARE_TEST
#include "SensorHardwareTestApplication.h"
#else
#include "PendulumApplication.h"
#endif

namespace {

#ifdef SENSOR_HARDWARE_TEST
SensorHardwareTestApplication app;
#else
PendulumApplication app;
#endif

}  // namespace

void setup() {
  app.begin();
}

void loop() {
  app.loop();
}
