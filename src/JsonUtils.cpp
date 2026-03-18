#include "JsonUtils.h"

String JsonEscape(const String &input) {
  String out;
  out.reserve(input.length() + 16);

  for (size_t i = 0; i < input.length(); ++i) {
    switch (input[i]) {
      case '\\':
        out += F("\\\\");
        break;
      case '"':
        out += F("\\\"");
        break;
      case '\n':
        out += F("\\n");
        break;
      case '\r':
        out += F("\\r");
        break;
      case '\t':
        out += F("\\t");
        break;
      default:
        out += input[i];
        break;
    }
  }

  return out;
}
