#pragma once

#include "Logger.h"
#include "PendulumController.h"
#include "WebInterface.h"

class PendulumApplication {
 public:
  PendulumApplication();

  void begin();
  void loop();

 private:
  RingLogger logger_;
  PendulumController controller_;
  WebInterface webInterface_;
};
