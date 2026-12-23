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
        // Always: feed the machine state (own-request replies included — the
        // Arduino vpTabelle works the same way). Then the user observer.
        this->machine_.feed(source, frame, n);
        if (this->observer_ != nullptr)
          this->observer_(source, frame, n, info);
      });
  this->relay_.set_clock([] { return millis(); });
  this->machine_.set_clock([] { return millis(); });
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
  this->machine_.tick();
  this->run_pending();
  // Event edges (US22): fired once per transition — shot ends (shot_laeuft
  // falls), machine becomes ready (bereit rises).
  bool shot = this->machine_.shot_laeuft();
  if (this->prev_shot_ && !shot)
    this->on_shot_done_callback_.call();
  this->prev_shot_ = shot;
  bool bereit = this->machine_.bereit();
  if (!this->prev_bereit_ && bereit)
    this->on_ready_callback_.call();
  this->prev_bereit_ = bereit;
  uint32_t now = millis();
  if (now - this->last_poll_ms_ >= this->poll_interval_ms_) {
    this->last_poll_ms_ = now;
    std::vector<uint8_t> poll = duo::vp_read_frame(0x0050, 9);
    this->send_to_display(poll.data(), poll.size());
  }
}

void DuoBridge::maschine_schalten(bool an) { this->queue_steps(duo::machine_steps(an, this->machine_.sprache())); }

void DuoBridge::tastendruck(int code, int page) { this->queue_steps(duo::keypress_steps(code, page)); }

void DuoBridge::uhr_stellen(int jj, int mm, int tt, int hh, int mi) {
  this->queue_steps(duo::clock_steps(this->machine_.sprache(), jj, mm, tt, hh, mi));
}

void DuoBridge::queue_steps(std::vector<duo::Step> steps) {
  if (!this->pending_.empty()) {
    ESP_LOGW(TAG, "Injektion abgewiesen — es läuft schon eine Sequenz");
    return;
  }
  uint32_t base = millis();
  this->pending_ = std::move(steps);
  this->pending_base_ms_ = base;
  this->run_pending();  // delay-0 frames go out immediately
}

void DuoBridge::run_pending() {
  if (this->pending_.empty())
    return;
  uint32_t now = millis();
  while (!this->pending_.empty() && now - this->pending_base_ms_ >= this->pending_[0].delay_ms) {
    const duo::Step &s = this->pending_.front();
    this->send_to_display(s.frame.data(), s.frame.size());
    this->pending_.erase(this->pending_.begin());
  }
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