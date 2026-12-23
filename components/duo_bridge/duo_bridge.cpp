#include "duo_bridge.h"

#include "esphome/core/log.h"

namespace esphome {
namespace duo_bridge {

static const char *const TAG = "duo_bridge";

void DuoBridge::setup() {
  // Scaffold: no bus traffic yet. Relay/sniff loop and Override injection
  // arrive with the parser-core ticket (#11).
  ESP_LOGI(TAG, "duo_bridge scaffold ready (display uart %p, mainboard uart %p)",
           static_cast<void *>(this->display_uart_),
           static_cast<void *>(this->mainboard_uart_));
}

void DuoBridge::loop() {
  // TODO(#11 parser core): drain both RX buffers every loop pass, feed the
  // frame parser, relay transparently, filter own requests, apply Overrides.
  // Cadence rules from the feasibility research: drain only buffered bytes
  // (never spin), stay under the 50 ms blocking threshold, and rely on
  // tx_buffer_size being set in YAML so injection never blocks the loop.
}

float DuoBridge::get_setup_priority() const { return setup_priority::HARDWARE; }

}  // namespace duo_bridge
}  // namespace esphome