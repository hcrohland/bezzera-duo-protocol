// PROTOTYPE — throwaway frame sync for the ESPHome desk probe (issue #4).
// Not production code. Portable C++ (no ESPHome deps) so the host replay
// harness (replay.cpp) and the firmware component share one implementation.
//
// Mini DGUS frame: C6 A5 <len:1B> <payload[len]>   (len counts cmd+payload,
// see tools/duo_sniff.py). Display 2.2 may speak 5A A5 instead. The Duo
// mainboard 2.1 occasionally glitches the first byte (E2/E6 for C6) — the
// Arduino bridge repairs it by lookahead; we do the same: a first byte in
// {C6,5A,E2,E6} followed by A5 starts a frame.
#pragma once
#include <cstddef>
#include <cstdint>

struct DuoFrameInfo {
  uint8_t kopf;   // header byte seen (C6 or 5A, after repair)
  uint8_t len;    // payload length after the length byte
};

class DuoFrameSync {
 public:
  // Feed one byte. On a complete frame returns the payload pointer (valid
  // until the next feed call) and fills info; nullptr otherwise.
  const uint8_t *feed(uint8_t b, DuoFrameInfo *info) {
    switch (state_) {
      case WARTEN:
        if (isKopf0(b)) {
          b0_ = b;
          state_ = KOPT;
        }
        break;
      case KOPT:
        if (b == 0xA5) {
          kopf_ = (b0_ == 0xE2 || b0_ == 0xE6) ? 0xC6 : b0_;
          repaired_ += (b0_ != kopf_) ? 1 : 0;
          state_ = LENGE;
        } else if (isKopf0(b)) {
          b0_ = b;  // restart with the newer candidate
        } else {
          state_ = WARTEN;  // stray byte, passed through upstream
        }
        break;
      case LENGE:
        len_ = b;
        if (len_ > MAX_LEN) {
          state_ = WARTEN;  // implausible, resync
        } else {
          idx_ = 0;
          state_ = DATE;
        }
        break;
      case DATE:
        buf_[idx_++] = b;
        if (idx_ == len_) {
          state_ = WARTEN;
          if (info) {
            info->kopf = kopf_;
            info->len = len_;
          }
          return buf_;
        }
        break;
    }
    return nullptr;
  }

  void resync() { state_ = WARTEN; }
  unsigned repaired() const { return repaired_; }

  static constexpr size_t MAX_LEN = 255;

 private:
  static bool isKopf0(uint8_t b) { return b == 0xC6 || b == 0x5A || b == 0xE2 || b == 0xE6; }
  enum State { WARTEN, KOPT, LENGE, DATE } state_ = WARTEN;
  uint8_t b0_ = 0, kopf_ = 0, len_ = 0, idx_ = 0;
  uint8_t buf_[MAX_LEN] = {};
  unsigned repaired_ = 0;
};