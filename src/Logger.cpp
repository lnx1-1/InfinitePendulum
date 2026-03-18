#include "Logger.h"

#include <cstdarg>

#include "JsonUtils.h"

void RingLogger::append(const char *format, ...) {
  char message[196];
  va_list args;
  va_start(args, format);
  vsnprintf(message, sizeof(message), format, args);
  va_end(args);

  char line[232];
  snprintf(line, sizeof(line), "[%10lu ms] %s", static_cast<unsigned long>(millis()), message);

  Serial.println(line);
  const size_t slot = sequence_ % kCapacity;
  ids_[slot] = ++sequence_;
  lines_[slot] = String(line);
}

String RingLogger::buildJsonSince(uint32_t sinceId) const {
  String json;
  json.reserve(1400);
  json += "{\"latest\":";
  json += String(sequence_);
  json += ",\"items\":[";

  bool first = true;
  for (size_t i = 0; i < kCapacity; ++i) {
    const size_t slot = (sequence_ + i + 1U) % kCapacity;
    if (ids_[slot] == 0 || ids_[slot] <= sinceId) {
      continue;
    }
    if (!first) {
      json += ',';
    }
    first = false;
    json += "{\"id\":";
    json += String(ids_[slot]);
    json += ",\"line\":\"";
    json += JsonEscape(lines_[slot]);
    json += "\"}";
  }

  json += "]}";
  return json;
}
