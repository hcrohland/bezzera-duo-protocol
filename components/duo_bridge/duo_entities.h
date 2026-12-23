// Native ESPHome entities for the Bezzera Duo bridge (issue #15): the
// Arduino MQTT layer's machine-state entities (bridge/duo_bridge ha_mqtt.h)
// as sensor/text_sensor/binary_sensor/switch/button, out of the box with
// sensible names and device classes. Values come from the pure machine-state
// core (duo_status.h), fed by the sniffed frames; injections (Maschine
// an/aus, Tastencode, Uhr stellen) go through the bridge's send_to_display.
// Scale entities (Gewicht/Durchfluss/Ziel/Tara/stopp) are deferred by the
// port verdict (issue #7 / ADR 0001) — see the README's deferral section.
#pragma once

#include "duo_bridge.h"
#include "duo_status.h"
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/button/button.h"
#include "esphome/components/number/number.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/switch/switch.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "esphome/core/component.h"
#include "esphome/core/log.h"

namespace esphome {
namespace duo_bridge {

// Which machine value a polling entity reports.
enum DuoValue {
  DUO_VALUE_KAFFEE,        // Kaffeekessel-Temperatur (Statusblock Wort 3)
  DUO_VALUE_SERVICE,       // Servicekessel-Temperatur (Wort 4)
  DUO_VALUE_DRUCK_PUMPE,   // Pumpendruck (Wort 5 / 2)
  DUO_VALUE_DRUCK_KESSEL,  // Druck Servicekessel (Wort 6 / 4)
  DUO_VALUE_STATUS,        // Zustand-Text
  DUO_VALUE_ALARM_TEXT,    // Alarmtext ("", wenn kein Alarm)
  DUO_VALUE_ALARM,         // Alarm aktiv
  DUO_VALUE_BEREIT,        // Maschine bereit (60 s am Sollwert)
  DUO_VALUE_BEZUG,         // Bezug laeuft (Ausgabe-Seite x06)
  DUO_VALUE_MASCHINE_AN,   // Maschine ein
  DUO_VALUE_BEZUEGE,       // Bezuege Maschine (total)
  DUO_VALUE_LETZTER_DAUER,  // Dauer des letzten Bezugs in s (Key: letzter_dauer)
};

// Shared polling base for the value entities: holds bridge + value and funnels
// update() into a per-entity publish() — the three DuoValue*Sensor classes
// differ only in the entity base and the publish extraction, so the polling
// plumbing lives here once. update() overrides PollingComponent::update()
// through this base; the Python class declarations still list the entity base
// + cg.PollingComponent (both remain bases of every concrete entity).
class DuoValuePoller : public PollingComponent {
 public:
  DuoValuePoller(DuoBridge *bridge, DuoValue value) : bridge_(bridge), value_(value) {}
  void update() override { this->publish(this->bridge_->machine()); }
  virtual void publish(const duo::DuoMachineState &m) = 0;

 protected:
  DuoBridge *bridge_;
  DuoValue value_;
};

class DuoValueSensor : public sensor::Sensor, public DuoValuePoller {
 public:
  DuoValueSensor(DuoBridge *bridge, DuoValue value) : DuoValuePoller(bridge, value) {}
  void publish(const duo::DuoMachineState &m) override {
    switch (this->value_) {
      case DUO_VALUE_KAFFEE: this->publish_state(m.temp_kaffee()); break;
      case DUO_VALUE_SERVICE: this->publish_state(m.temp_service()); break;
      case DUO_VALUE_DRUCK_PUMPE: this->publish_state(m.druck_pumpe()); break;
      case DUO_VALUE_DRUCK_KESSEL: this->publish_state(m.druck_kessel()); break;
      case DUO_VALUE_BEZUEGE: this->publish_state(m.bezuege_maschine()); break;
      case DUO_VALUE_LETZTER_DAUER: this->publish_state(m.letzte_bezug_dauer()); break;
      default: break;
    }
  }
  void dump_config() override { ESP_LOGCONFIG("duo_bridge", "DuoValueSensor"); }
};

class DuoValueTextSensor : public text_sensor::TextSensor, public DuoValuePoller {
 public:
  DuoValueTextSensor(DuoBridge *bridge, DuoValue value) : DuoValuePoller(bridge, value) {}
  void publish(const duo::DuoMachineState &m) override {
    if (this->value_ == DUO_VALUE_STATUS)
      this->publish_state(m.status_text());
    else
      this->publish_state(m.alarm_text() ? m.alarm_text() : "");
  }
  void dump_config() override { ESP_LOGCONFIG("duo_bridge", "DuoValueTextSensor"); }
};

class DuoValueBinarySensor : public binary_sensor::BinarySensor, public DuoValuePoller {
 public:
  DuoValueBinarySensor(DuoBridge *bridge, DuoValue value) : DuoValuePoller(bridge, value) {}
  void publish(const duo::DuoMachineState &m) override {
    switch (this->value_) {
      case DUO_VALUE_ALARM: this->publish_state(m.alarm_text() != nullptr); break;
      case DUO_VALUE_BEREIT: this->publish_state(m.bereit()); break;
      case DUO_VALUE_BEZUG: this->publish_state(m.shot_laeuft()); break;
      case DUO_VALUE_MASCHINE_AN: this->publish_state(m.machine_on()); break;
      default: break;
    }
  }
  void dump_config() override { ESP_LOGCONFIG("duo_bridge", "DuoValueBinarySensor"); }
};

// Maschine an/aus wie die Display-Tasten (Tastencode 1/0 + Start-/Standby-Seite).
// Der Zustand wird laufend aus der Leitung nachgefuehrt (pollend), write_state
// injiziert die Tasten und meldet optimistisch.
class DuoMachineSwitch : public switch_::Switch, public PollingComponent {
 public:
  explicit DuoMachineSwitch(DuoBridge *bridge) : bridge_(bridge) {}
  void update() override { this->publish_state(this->bridge_->machine().machine_on()); }
  void write_state(bool state) override {
    this->bridge_->maschine_schalten(state);
    this->publish_state(state);
  }
  void dump_config() override { ESP_LOGCONFIG("duo_bridge", "DuoMachineSwitch"); }

 protected:
  DuoBridge *bridge_;
};

// Tastencode wie eine Beruehrung (VP 0x0000, optional Folgeseite).
class DuoKeypressButton : public button::Button {
 public:
  DuoKeypressButton(DuoBridge *bridge, int code, int page) : bridge_(bridge), code_(code), page_(page) {}
  void press_action() override { this->bridge_->tastendruck(this->code_, this->page_); }

 protected:
  DuoBridge *bridge_;
  int code_;
  int page_;
};

// Uhr stellen: Werteeingabe (number), uebernommen per "Uhr stellen"-Taste —
// die Sequenz wie ueber die Seite "Datum und Uhrzeit" (code 23 -> x57 ->
// 0x002E schreiben -> OK). control() uebernimmt den Wert nur.
class DuoClockNumber : public number::Number {
 public:
  void control(float value) override { this->publish_state(value); }
};

class DuoClockButton : public button::Button {
 public:
  // codegen builds the button via button.new_button(config, var) — the bridge
  // arrives in the constructor (set_bridge stays for manual wiring).
  explicit DuoClockButton(DuoBridge *bridge) : bridge_(bridge) {}
  void set_stunde(number::Number *n) { this->stunde_ = n; }
  void set_minute(number::Number *n) { this->minute_ = n; }
  void set_tag(number::Number *n) { this->tag_ = n; }
  void set_monat(number::Number *n) { this->monat_ = n; }
  void set_jahr(number::Number *n) { this->jahr_ = n; }
  void set_bridge(DuoBridge *b) { this->bridge_ = b; }
  void press_action() override {
    if (!this->bridge_ || !this->stunde_ || !this->minute_ || !this->tag_ || !this->monat_ || !this->jahr_)
      return;
    // Named struct instead of five bare ints — no swap hazard between the
    // number entities, clock_steps and uhr_stellen.
    duo::ClockTime zeit;
    zeit.jahr = (int) this->jahr_->state;
    zeit.monat = (int) this->monat_->state;
    zeit.tag = (int) this->tag_->state;
    zeit.stunde = (int) this->stunde_->state;
    zeit.minute = (int) this->minute_->state;
    this->bridge_->uhr_stellen(zeit);
  }

 protected:
  DuoBridge *bridge_ = nullptr;
  number::Number *stunde_ = nullptr, *minute_ = nullptr, *tag_ = nullptr, *monat_ = nullptr, *jahr_ = nullptr;
};

}  // namespace duo_bridge
}  // namespace esphome