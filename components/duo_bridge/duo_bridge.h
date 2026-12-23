// ESPHome external component: Bezzera Duo bus bridge. One instance owns
// both UART hubs of the halved CN6 line and mirrors the Arduino bridge's
// pump(): transparent relay in both directions, frame sniffing hook, mode-0
// Override injection, own-request filtering. The pure protocol core lives in
// duo_core.h (issue #13); entities and observability land in later tickets
// of #11.
#pragma once

#include <functional>
#include <vector>

#include "duo_core.h"
#include "duo_status.h"
#include "esphome/components/uart/uart.h"
#include "esphome/core/component.h"
#include "esphome/core/helpers.h"  // LazyCallbackManager (on_shot_done / on_ready)

namespace esphome {
namespace duo_bridge {

// Sniffing hook type: one callback per decoded frame — source side, raw wire
// bytes (mainboard glitch headers arrive repaired, as on the wire), decoded
// info. Own-request replies are reported here too, they are just never
// relayed. At namespace scope so both the class member and the free
// make_frame_log_observer() below can see it.
using FrameObserver =
    std::function<void(duo::DuoRelay::Side source, const uint8_t *frame, size_t n, const duo::FrameInfo &info)>;

class DuoBridge : public Component {
 public:
  void setup() override;
  void loop() override;
  float get_setup_priority() const override;

  void set_display_uart(uart::UARTComponent *uart) { this->display_uart_ = uart; }
  void set_mainboard_uart(uart::UARTComponent *uart) { this->mainboard_uart_ = uart; }

  // Sniffing hook (FrameObserver, see namespace scope above): make_frame_log_observer()
  // is the component's own consumer of this hook (issue #16, config-gated
  // frame_log): it logs each decoded frame at debug level.
  void set_frame_observer(FrameObserver fn) { this->observer_ = std::move(fn); }

  // Mode-0 emulation: rewrite the value of the next `replies` single-VP-read
  // replies for `vp` on the display -> mainboard path (0 = unlimited).
  void arm_override(uint16_t vp, uint16_t value, uint32_t replies) {
    this->relay_.arm_override(vp, value, replies);
  }

  // Bridge-initiated traffic toward the display (e.g. status polls, raw
  // writes): goes straight to the display UART; reads are remembered so
  // their replies are consumed and never reach the mainboard (Arduino
  // "eigene Anfrage").
  void send_to_display(const uint8_t *data, size_t n);

  // ── Entities (issue #15) ──────────────────────────────────────────────────
  // The decoded machine state, fed by every sniffed frame; entities poll it.
  const duo::DuoMachineState &machine() const { return this->machine_; }

  // Status poll interval in ms: the bridge reads VP 0x0050 itself so the
  // status stays fresh even where the mainboard's own cadence is unknown
  // (the reply is consumed by the own-request filter, the observer sees it).
  void set_status_poll_interval(uint32_t ms) { this->poll_interval_ms_ = ms; }

  // Injection sequences (queued with their Arduino ablauf delays; a running
  // sequence refuses new ones, parity with ablaufLaeuft):
  void maschine_schalten(bool an);
  void tastendruck(int code, int page);
  void uhr_stellen(const duo::ClockTime &zeit);

  // Events (spec US22; parity with the Arduino bridge's ereignis topic:
  // bezug_fertig -> on_shot_done, ready -> on_ready). Fired once per state
  // transition from loop(): on_shot_done when a shot ends, on_ready when
  // the machine holds brew temperature. The firmware only detects — wire
  // notifications (ntfy, Telegram, ...) in HA via the on_shot_done /
  // on_ready automations.
  // bezug_start / ziel_erreicht stay with the scale set (flow/weight based,
  // deferred — see README).
  template<typename F> void add_on_shot_done_callback(F &&callback) {
    this->on_shot_done_callback_.add(std::forward<F>(callback));
  }
  template<typename F> void add_on_ready_callback(F &&callback) {
    this->on_ready_callback_.add(std::forward<F>(callback));
  }

 protected:
  // Drain one UART's buffered RX bytes into the relay. Only bytes already
  // buffered are taken (never spin); the loop stays under the 50 ms blocking
  // threshold and tx_buffer_size in YAML keeps the relay writes unblocked.
  void pump(duo::DuoRelay::Side side, uart::UARTComponent *uart);
  void queue_steps(std::vector<duo::Step> steps);
  void run_pending();

  duo::DuoRelay relay_;
  uart::UARTComponent *display_uart_ = nullptr;   // display TXD in, mainboard RX out
  uart::UARTComponent *mainboard_uart_ = nullptr;  // mainboard TX in, display RXD out
  FrameObserver observer_;
  duo::DuoMachineState machine_;
  LazyCallbackManager<void()> on_shot_done_callback_, on_ready_callback_;
  bool prev_shot_ = false, prev_bereit_ = false;  // event edges (fired once per transition)
  uint32_t poll_interval_ms_ = 5000;
  uint32_t last_poll_ms_ = 0;
  std::vector<duo::Step> pending_;
  uint32_t pending_base_ms_ = 0;
};

// Frame observer that logs each decoded frame at debug level (issue #16),
// parity with the Arduino bridge's USB protocol debug output. Wired by the
// config-gated frame_log option (off by default): unset = no observer, the
// relay path stays untouched.
FrameObserver make_frame_log_observer();

}  // namespace duo_bridge
}  // namespace esphome