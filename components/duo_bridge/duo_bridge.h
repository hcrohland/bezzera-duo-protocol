// ESPHome external component: Bezzera Duo bus bridge (scaffold, issue #12).
// One instance owns both UART hubs of the halved CN6 line, mirroring the
// Arduino bridge's pump(). The frame parser (DuoFrameSync on branch
// probe/duo-probe), the relay/sniff runtime, and Override injection land in
// later tickets of #11 — this is the structural shell only.
#pragma once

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

 protected:
  uart::UARTComponent *display_uart_ = nullptr;   // display TXD in, mainboard RX out
  uart::UARTComponent *mainboard_uart_ = nullptr;  // mainboard TX in, display RXD out
};

}  // namespace duo_bridge
}  // namespace esphome