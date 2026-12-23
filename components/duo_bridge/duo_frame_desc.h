// One-line description of a decoded sniffed frame (issue #16): the log
// surface of the config-gated frame_log option, parity with the Arduino
// bridge's USB protocol debug output. Pure — no ESPHome dependencies, so it
// is covered by the host harness (tests/host/duo_core_harness.cpp).
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>

#include "duo_core.h"

namespace duo {

// Direction, cmd, VP where the frame has one (0x82 write, 0x83 read/report)
// and the payload as hex: "display->mainboard 0x82 VP 0x0063 data 00 15".
inline std::string describe_frame(DuoRelay::Side source, const uint8_t *frame, size_t n) {
  std::string s = source == DuoRelay::Side::kDisplay ? "display->mainboard " : "mainboard->display ";
  char buf[16];
  snprintf(buf, sizeof buf, "0x%02X", frame[3]);
  s += buf;
  size_t data_at = 4;  // payload starts after cmd + 2 VP bytes, when present
  if ((frame[3] == 0x82 || frame[3] == 0x83) && n >= 6) {
    snprintf(buf, sizeof buf, " VP 0x%04X", (unsigned)(frame[4] << 8 | frame[5]));
    s += buf;
    data_at = 6;
  }
  s += " data";
  for (size_t i = data_at; i < n; i++) {
    snprintf(buf, sizeof buf, " %02X", frame[i]);
    s += buf;
  }
  return s;
}

}  // namespace duo