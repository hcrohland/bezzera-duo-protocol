// PROTOTYPE — throwaway. See __init__.py. Owns one UART bus: sniffs + logs
// C6 A5 frames, sends one handshake frame at startup to prove injection.
#pragma once

#include "esphome/components/uart/uart.h"
#include "esphome/core/component.h"
#include "esphome/core/defines.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"

#include "duo_frame.h"

namespace esphome {
namespace duo_probe {

static const char *const TAG = "duo_probe";

class DuoProbe : public uart::UARTDevice, public Component {
 public:
  void setup() override {
    // Inject proof: ask the far side for register 0x00 (version), like the
    // Arduino bridge's kopfSuchen(). Non-blocking: tx_buffer_size is set.
    static const uint8_t HANDSHAKE[] = {0xC6, 0xA5, 0x04, 0x80, 0x00, 0x00, 0x00};
    ESP_LOGI(TAG, "probe up, sending handshake (%u bytes)", (unsigned)sizeof(HANDSHAKE));
    this->write_array(HANDSHAKE, sizeof(HANDSHAKE));
  }

  void loop() override {
    // Drain only what is already buffered — never blocks the cooperative loop.
    this->read_available([this](uint8_t b) {
      DuoFrameInfo info{};
      const uint8_t *frame = this->sync_.feed(b, &info);
      if (frame == nullptr) return;
      char hex[2 * DuoFrameSync::MAX_LEN + 1];
      unsigned o = 0;
      for (uint8_t k = 0; k < info.len; k++) o += snprintf(hex + o, sizeof(hex) - o, "%02X ", frame[k]);
      hex[o ? o - 1 : 0] = '\0';
      ESP_LOGD(TAG, "frame kopf=%02X len=%u: %s", info.kopf, info.len, hex);
      this->frames_++;
    });
  }

  float get_setup_priority() const override { return setup_priority::HARDWARE; }

  unsigned frames() const { return this->frames_; }

 protected:
  DuoFrameSync sync_;
  unsigned frames_ = 0;
};

}  // namespace duo_probe
}  // namespace esphome