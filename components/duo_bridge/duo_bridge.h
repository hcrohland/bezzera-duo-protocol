// ESPHome external component: Bezzera Duo bus bridge. One instance owns
// both UART hubs of the halved CN6 line and mirrors the Arduino bridge's
// pump(): transparent relay in both directions, frame sniffing hook, mode-0
// Override injection, own-request filtering. The pure protocol core lives in
// duo_core.h (issue #13); entities and observability land in later tickets
// of #11.
#pragma once

#include <functional>

#include "duo_core.h"
#include "esphome/components/uart/uart.h"
#include "esphome/core/component.h"

namespace esphome {
namespace duo_bridge {

class DuoBridge : public Component {
 public:
  void setup() override;
  void loop() override;
  float get_setup_priority() const override;

  void set_display_uart(uart::UARTComponent *uart) { this->display_uart_ = uart; }
  void set_mainboard_uart(uart::UARTComponent *uart) { this->mainboard_uart_ = uart; }

  // Sniffing hook: one callback per decoded frame — source side, raw wire
  // bytes (mainboard glitch headers arrive repaired, as on the wire), decoded
  // info. Own-request replies are reported here too, they are just never
  // relayed. make_frame_log_observer() is the component's own consumer of
  // this hook (issue #16, config-gated frame_log): it logs each decoded
  // frame at debug level.
  using FrameObserver =
      std::function<void(duo::DuoRelay::Side source, const uint8_t *frame, size_t n, const duo::FrameInfo &info)>;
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

 protected:
  // Drain one UART's buffered RX bytes into the relay. Only bytes already
  // buffered are taken (never spin); the loop stays under the 50 ms blocking
  // threshold and tx_buffer_size in YAML keeps the relay writes unblocked.
  void pump(duo::DuoRelay::Side side, uart::UARTComponent *uart);

  duo::DuoRelay relay_;
  uart::UARTComponent *display_uart_ = nullptr;   // display TXD in, mainboard RX out
  uart::UARTComponent *mainboard_uart_ = nullptr;  // mainboard TX in, display RXD out
  FrameObserver observer_;
};

// Frame observer that logs each decoded frame at debug level (issue #16),
// parity with the Arduino bridge's USB protocol debug output. Wired by the
// config-gated frame_log option (off by default): unset = no observer, the
// relay path stays untouched.
FrameObserver make_frame_log_observer();

}  // namespace duo_bridge
}  // namespace esphome