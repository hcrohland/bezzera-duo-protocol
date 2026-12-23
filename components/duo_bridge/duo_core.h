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
// parser repairs it for decoding by lookahead. On the wire the relay
// repairs the glitched header of mainboard frames to C6 before forwarding —
// parity with the Arduino bridge, which does the same; docs/versionen.md
// records why it matters: the display drops frames with a corrupted first
// byte, and with the repair the machine boots reliably. The display side
// stays byte-transparent: the Arduino bridge never reframes E2/E6 from the
// display either (they pass through as strays — same wire bytes).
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
// embedded DuoFrameSync: mainboard frames go out on the wire with the
// repaired header (the display drops corrupted ones — parity with the
// Arduino bridge), the display side stays byte-transparent.
//
// Override (emulation mode 0, port of the Arduino bridge): rewrite the
// value of the next n display replies to a single-VP read
// (C6 A5 06 83 vpH vpL 01 wH wL). n == 0 is unlimited. Overrides apply to
// the display -> mainboard direction only.
//
// Own-request filtering (Arduino bridge's "eigene Anfrage"): reads the
// bridge itself sends to the display are remembered via note_own_request;
// their replies are consumed here — sniffed, never relayed to the mainboard,
// which must not see answers to questions it never asked. VP 0x0000/0x0001
// are excluded: the mainboard polls those itself every 100 ms
// (Verbindungstest), so its replies are indistinguishable from the
// bridge's own. When the mainboard reads the same address itself within the
// window, the entry is cancelled (cancel_own_request): the replies are no
// longer attributable, and the mainboard's own reply must never be swallowed
// (US10 transparency). The bridge's poll reply may then leak to the
// mainboard — harmless, the mainboard asked the same question.
class DuoRelay {
 public:
  enum class Side { kDisplay, kMainboard };
  using ByteOutput = std::function<void(Side dest, const uint8_t *data, size_t n)>;
  using FrameHandler = std::function<void(Side source, const uint8_t *frame, size_t n, const FrameInfo &info)>;
  // Millisecond clock for own-request expiry and the stall flush (Arduino
  // millis()). Without one, neither ever fires — the component and the
  // harness always set it.
  using Clock = std::function<uint32_t()>;

  void set_byte_output(ByteOutput fn) { output_ = std::move(fn); }
  void set_frame_handler(FrameHandler fn) { on_frame_ = std::move(fn); }
  void set_clock(Clock fn) {
    if (fn) clock_ = std::move(fn);
  }

  void arm_override(uint16_t vp, uint16_t value, uint32_t replies) {
    for (auto &o : overrides_) {
      if (!o.active) {
        o = {true, vp, value, replies};
        return;
      }
    }
  }

  // Remember a bridge-initiated read toward the display (port of the
  // Arduino bridge's eigeneAnfrageMerken): 0x83 VP reads (frame >= 7 bytes,
  // so vp + read length are present) and 0x81 register reads; anything
  // else is ignored.
  void note_own_request(const uint8_t *frame, size_t n) {
    if (n < 6 || frame[0] != 0xC6 || frame[1] != 0xA5) return;
    uint16_t adr;
    if (frame[3] == 0x83 && n >= 7)
      adr = (uint16_t)(frame[4] << 8 | frame[5]);
    else if (frame[3] == 0x81)
      adr = frame[4];
    else
      return;
    if (frame[3] == 0x83 && adr <= 1) return;  // Verbindungstest range: the mainboard polls it itself
    OwnRequest *slot = &own_[0];
    for (auto &e : own_)
      if (!e.cmd || clock_() - e.ms > kOwnWindowMs) slot = &e;
    *slot = {frame[3], adr, clock_()};
  }

  unsigned repaired(Side side) const { return sync_[idx(side)].sync.repaired(); }

  // Emit anything still pending (a frame that never completed) raw to the
  // far side — mirrors the Arduino bridge's 5 ms stall flush, so no byte is
  // ever held back at end of stream.
  void flush() {
    for (size_t s = 0; s < 2; s++)
      flush_side(s);
  }

  // Arduino pump(): an unfinished frame goes out raw after 5 ms of silence
  // on that side, so no byte is held back at end of stream. Call once per
  // loop pass, after feeding both UARTs.
  void flush_stalled() {
    uint32_t now = clock_();
    for (size_t s = 0; s < 2; s++)
      if (!sync_[s].pending.empty() && now - last_byte_ms_[s] > kStallMs)
        flush_side(s);
  }

  void feed(Side side, uint8_t b) {
    SideState &st = sync_[idx(side)];
    last_byte_ms_[idx(side)] = clock_();  // Arduino pump(): letztesUs je Byte
    FrameInfo info{};
    st.sync.feed(b, &info);  // decode; completion detected via pending below

    if (st.pending.empty()) {
      start_or_stray(side, b);
      return;
    }
    if (st.pending.size() == 1 && b != 0xA5) {
      emit(other(side), &st.pending[0], 1);  // candidate was a stray
      st.pending.clear();
      start_or_stray(side, b);
      return;
    }
    st.pending.push_back(b);
    if (st.pending.size() >= 3 && st.pending.size() == 3 + st.pending[2]) {
      if (side == Side::kMainboard && st.pending[0] != info.header)
        st.pending[0] = info.header;  // glitched header: repaired on the wire (parity, see above)
      if (side == Side::kMainboard)
        cancel_own_request(st.pending);  // mainboard reads it itself: stop consuming its replies
      // Reply to a bridge read: sniffed, never relayed, never Override
      // (Arduino eigeneAntwort returns before the Override block).
      bool own = side == Side::kDisplay && own_request_match(st.pending.data(), st.pending.size());
      if (!own && side == Side::kDisplay)
        apply_overrides(st.pending);
      if (on_frame_)
        on_frame_(side, st.pending.data(), st.pending.size(), info);
      if (!own)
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
  // Pending bytes out raw to the far side, parser reset — the shared body of
  // flush() and flush_stalled().
  void flush_side(size_t s) {
    SideState &st = sync_[s];
    if (st.pending.empty())
      return;
    emit(other(static_cast<Side>(s)), st.pending.data(), st.pending.size());
    st.pending.clear();
    st.sync.reset();
  }
  // A byte with no frame pending: a header candidate starts a new frame,
  // anything else is a stray passed through upstream (feed() entry, and
  // after a flushed stray candidate).
  void start_or_stray(Side side, uint8_t b) {
    if (DuoFrameSync::isHeaderCandidate(b))
      sync_[idx(side)].pending.push_back(b);
    else
      emit(other(side), &b, 1);
  }
  // Port of the Arduino bridge's eigeneAntwort: a reply whose cmd+adresse
  // matches a remembered read (within the window) is the bridge's own —
  // consumed here, never relayed. Returns true when consumed.
  bool own_request_match(const uint8_t *frame, size_t n) {
    if (n < 6) return false;
    uint16_t adr = frame[3] == 0x83 ? (uint16_t)(frame[4] << 8 | frame[5]) : frame[4];
    uint32_t now = clock_();
    for (auto &e : own_) {
      if (e.cmd && e.cmd == frame[3] && e.adr == adr && now - e.ms < kOwnWindowMs) {
        e.cmd = 0;  // consumed
        return true;
      }
    }
    return false;
  }
  // A mainboard-side read of a remembered address: cancel that entry (no
  // Arduino equivalent — the port tightens the filter so a mainboard-initiated
  // read's reply is never swallowed, US10). 0x83 carries the VP in bytes
  // 4–5, 0x81 the register in byte 4.
  void cancel_own_request(const std::vector<uint8_t> &frame) {
    if (frame.size() < 4)
      return;
    uint8_t cmd = frame[3];
    if (cmd == 0x83 && frame.size() >= 6) {
      uint16_t adr = (uint16_t)(frame[4] << 8 | frame[5]);
      for (auto &e : own_)
        if (e.cmd == 0x83 && e.adr == adr)
          e.cmd = 0;
    } else if (cmd == 0x81 && frame.size() >= 5) {
      for (auto &e : own_)
        if (e.cmd == 0x81 && e.adr == frame[4])
          e.cmd = 0;
    }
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
  struct OwnRequest {
    uint8_t cmd = 0;  // 0x81 register, 0x83 VP; 0 = free
    uint16_t adr = 0;
    uint32_t ms = 0;
  };
  static constexpr uint32_t kOwnWindowMs = 500;  // Arduino eigeneAntwort window
  static constexpr uint32_t kStallMs = 5;        // Arduino pump(): 5 ms stall flush (ms clock)
  static constexpr size_t kOwnSlots = 4;
  SideState sync_[2];
  uint32_t last_byte_ms_[2] = {0, 0};
  Override overrides_[8];
  OwnRequest own_[kOwnSlots];
  ByteOutput output_;
  FrameHandler on_frame_;
  Clock clock_ = [] { return 0u; };
};

}  // namespace duo