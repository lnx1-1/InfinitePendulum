#pragma once

class ILoopService {
 public:
  virtual ~ILoopService() = default;
  virtual void service() = 0;
};
