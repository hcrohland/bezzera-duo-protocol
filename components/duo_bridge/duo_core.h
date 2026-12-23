// Pure protocol core for the Bezzera Duo bus bridge (issue #13): frame
// parser + transparent relay with mode-0 Override injection. No ESPHome
// dependencies — compiled and tested host-side by tests/host/
// duo_core_harness.cpp, wired into the component loop in issue #14.
//
// FrameSync is a port of DuoFrameSync on branch probe/duo-probe.
//
// Mini DGUS frame: <C6|5A> A5 <len:1B> <payload[len]> — len counts
// cmd+payload, no CRC. Display 2.2 may speak 5A A5. The Duo mainboard 2.1
// occasionally glitches the first byte after a pause (E2/E6 for C6); the
// parser repairs it for decoding by lookahead, never on the wire: the
// relay stays transparent, glitched bytes are echoed as received.
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

namespace duo {

struct FrameInfo {
  uint8_t header;  // header byte seen (C6 or 5A, after repair)
  uint8_t length;  // payload length after the length byte (cmd+payload)
};

class DuoFrameSync {
 public:
  // Feed one byte. On a complete frame returns the payload pointer (valid
  // until the next feed call) and fills info; nullptr otherwise.
  const uint8_t *feed(uint8_t b, FrameInfo *info) {
    switch (state_) {
      case WAIT:
        if (isHeaderCandidate(b)) {
          b0_ = b;
          state_ = HEADER;
        }
        break;
      case HEADER:
        if (b == 0xA5) {
          header_ = (b0_ == 0xE2 || b0_ == 0xE6) ? 0xC6 : b0_;
          repaired_ += (b0_ != header_) ? 1 : 0;
          state_ = LENGTH;
        } else if (isHeaderCandidate(b)) {
          b0_ = b;  // restart with the newer candidate
        } else {
          state_ = WAIT;  // stray byte, passed through upstream
        }
        break;
      case LENGTH:
        len_ = b;
        if (len_ > kMaxLen) {
          state_ = WAIT;  // implausible, resync
        } else {
          idx_ = 0;
          state_ = DATA;
        }
        break;
      case DATA:
        buf_[idx_++] = b;
        if (idx_ == len_) {
          state_ = WAIT;
          if (info) {
            info->header = header_;
            info->length = len_;
          }
          return buf_;
        }
        break;
    }
    return nullptr;
  }

  void reset() { state_ = WAIT; }
  unsigned repaired() const { return repaired_; }

  // Byte that can start a frame (header candidate incl. glitched C6).
  static bool isHeaderCandidate(uint8_t b) { return b == 0xC6 || b == 0x5A || b == 0xE2 || b == 0xE6; }

  static constexpr size_t kMaxLen = 255;

 private:
  enum State { WAIT, HEADER, LENGTH, DATA } state_ = WAIT;
  uint8_t b0_ = 0, header_ = 0, len_ = 0, idx_ = 0;
  uint8_t buf_[kMaxLen] = {};
  unsigned repaired_ = 0;
};

// Transparent relay over both UART hubs: every received byte goes back out
// on the far side, in order — strays immediately, frame bytes buffered from
// the first header candidate until the frame is whole (that is also where
// mode-0 Overrides rewrite them). Frame completion is decoded by an
// embedded DuoFrameSync, so the frame handler sees the repaired header
// while the wire keeps the original bytes.
//
// Override (emulation mode 0, port of the Arduino bridge): rewrite the
// value of the next n display replies to a single-VP read
// (C6 A5 06 83 vpH vpL 01 wH wL). n == 0 is unlimited. Overrides apply to
// the display -> mainboard direction only.
class DuoRelay {
 public:
  enum class Side { kDisplay, kMainboard };
  using ByteOutput = std::function<void(Side dest, const uint8_t *data, size_t n)>;
  using FrameHandler = std::function<void(Side source, const uint8_t *frame, size_t n, const FrameInfo &info)>;

  void set_byte_output(ByteOutput fn) { output_ = std::move(fn); }
  void set_frame_handler(FrameHandler fn) { on_frame_ = std::move(fn); }

  void arm_override(uint16_t vp, uint16_t value, uint32_t replies) {
    for (auto &o : overrides_) {
      if (!o.active) {
        o = {true, vp, value, replies};
        return;
      }
    }
  }

  unsigned repaired(Side side) const { return sync_[idx(side)].sync.repaired(); }

  // Emit anything still pending (a frame that never completed) raw to the
  // far side — mirrors the Arduino bridge's 5 ms stall flush, so no byte is
  // ever held back at end of stream.
  void flush() {
    for (size_t s = 0; s < 2; s++) {
      SideState &st = sync_[s];
      if (!st.pending.empty()) {
        emit(other(static_cast<Side>(s)), st.pending.data(), st.pending.size());
        st.pending.clear();
        st.sync.reset();
      }
    }
  }

  void feed(Side side, uint8_t b) {
    SideState &st = sync_[idx(side)];
    FrameInfo info{};
    st.sync.feed(b, &info);  // decode; completion detected via pending below

    if (st.pending.empty()) {
      if (DuoFrameSync::isHeaderCandidate(b))
        st.pending.push_back(b);
      else if (output_)
        emit(other(side), &b, 1);
      return;
    }
    if (st.pending.size() == 1 && b != 0xA5) {
      emit(other(side), &st.pending[0], 1);  // candidate was a stray
      st.pending.clear();
      if (DuoFrameSync::isHeaderCandidate(b))
        st.pending.push_back(b);
      else if (output_)
        emit(other(side), &b, 1);
      return;
    }
    st.pending.push_back(b);
    if (st.pending.size() >= 3 && st.pending.size() == 3 + st.pending[2]) {
      if (side == Side::kDisplay)
        apply_overrides(st.pending);
      if (on_frame_)
        on_frame_(side, st.pending.data(), st.pending.size(), info);
      emit(other(side), st.pending.data(), st.pending.size());
      st.pending.clear();
    }
  }

 private:
  static Side other(Side s) { return s == Side::kDisplay ? Side::kMainboard : Side::kDisplay; }
  static size_t idx(Side s) { return s == Side::kDisplay ? 0 : 1; }
  void emit(Side dest, const uint8_t *data, size_t n) {
    if (output_) output_(dest, data, n);
  }
  void apply_overrides(std::vector<uint8_t> &frame) {
    // Payload (frame[3..]) of a single-VP read reply: 83 vpH vpL 01 wH wL.
    if (frame.size() != 9 || frame[3] != 0x83 || frame[6] != 0x01) return;
    uint16_t vp = (uint16_t)(frame[4] << 8 | frame[5]);
    for (auto &o : overrides_) {
      if (!o.active || o.vp != vp) continue;
      frame[7] = o.value >> 8;
      frame[8] = o.value & 0xFF;
      if (o.replies > 0 && --o.replies == 0) o.active = false;
      return;
    }
  }

  struct SideState {
    DuoFrameSync sync;
    std::vector<uint8_t> pending;  // bytes since the first header candidate
  };
  struct Override {
    bool active = false;
    uint16_t vp = 0, value = 0;
    uint32_t replies = 0;
  };
  SideState sync_[2];
  Override overrides_[8];
  ByteOutput output_;
  FrameHandler on_frame_;
};

}  // namespace duo