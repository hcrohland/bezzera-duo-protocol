#include "duo_bridge.h"

#include "duo_frame_desc.h"
#include "esphome/core/application.h"  // esphome::millis
#include "esphome/core/log.h"

namespace esphome {
namespace duo_bridge {

static const char *const TAG = "duo_bridge";

void DuoBridge::setup() {
  // One relay instance owns both hubs (the Arduino bridge's pump()). The
  // byte output writes straight to the far-side UART — tx_buffer_size >= 256
  // in YAML keeps these writes from blocking the loop.
  this->relay_.set_byte_output([this](duo::DuoRelay::Side dest, const uint8_t *data, size_t n) {
    uart::UARTComponent *uart = dest == duo::DuoRelay::Side::kDisplay ? this->display_uart_ : this->mainboard_uart_;
    if (uart != nullptr)
      uart->write_array(data, n);
  });
  this->relay_.set_frame_handler(
      [this](duo::DuoRelay::Side source, const uint8_t *frame, size_t n, const duo::FrameInfo &info) {
        if (this->observer_ != nullptr)
          this->observer_(source, frame, n, info);
      });
  this->relay_.set_clock([] { return millis(); });
  ESP_LOGI(TAG, "duo_bridge relay ready (display uart %p, mainboard uart %p)",
           static_cast<void *>(this->display_uart_), static_cast<void *>(this->mainboard_uart_));
}

void DuoBridge::loop() {
  // Drain only what is buffered (never spin), relay both directions, then
  // release partial frames stalled > 5 ms so no byte is held back at end of
  // stream (Arduino pump() parity).
  this->pump(duo::DuoRelay::Side::kDisplay, this->display_uart_);
  this->pump(duo::DuoRelay::Side::kMainboard, this->mainboard_uart_);
  this->relay_.flush_stalled();
}

void DuoBridge::pump(duo::DuoRelay::Side side, uart::UARTComponent *uart) {
  if (uart == nullptr)
    return;
  while (uart->available() > 0) {
    uint8_t b;
    if (!uart->read_byte(&b))
      break;
    this->relay_.feed(side, b);
  }
}

void DuoBridge::send_to_display(const uint8_t *data, size_t n) {
  if (this->display_uart_ != nullptr)
    this->display_uart_->write_array(data, n);
  this->relay_.note_own_request(data, n);  // reads: replies consumed, never relayed
}

float DuoBridge::get_setup_priority() const { return setup_priority::HARDWARE; }

FrameObserver make_frame_log_observer() {
  return [](duo::DuoRelay::Side source, const uint8_t *frame, size_t n, const duo::FrameInfo &) {
    ESP_LOGD(TAG, "%s", duo::describe_frame(source, frame, n).c_str());
  };
}

}  // namespace duo_bridge
}  // namespace esphome