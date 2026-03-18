#pragma once

#include <Arduino.h>

class RingLogger {
 public:
  void append(const char *format, ...);
  String buildJsonSince(uint32_t sinceId) const;
  uint32_t latestSequence() const {
    return sequence_;
  }

 private:
  static constexpr size_t kCapacity = 64;

  String lines_[kCapacity];
  uint32_t ids_[kCapacity] = {};
  uint32_t sequence_ = 0;
};
