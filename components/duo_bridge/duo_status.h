// Machine-state core for the Bezzera Duo bus bridge (issue #15): the ESPHome
// port of the Arduino bridge's decode paths — VP 0x0050 status block
// (zusatz.h), Zustand/Alarm/Tastenwert (zusatz.h), shot tracking over page
// x06 and the counters (shots.h), ready (shots.h maschineBereit) — plus the
// injection frame builders for the HA-side commands (maschineSchalten,
// uhrStellen, Tastencode writes). Pure: no ESPHome dependencies, compiled
// and tested host-side by tests/host/duo_status_harness.cpp.
#pragma once

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "duo_core.h"

namespace duo {

// ─── Injection frames (parity: Arduino befehl() encodings) ─────────────────
// VP write: C6 A5 <len> 82 <vpH> <vpL> <words BE>; page: C6 A5 05 80 03 <val>;
// the len byte counts cmd+payload.

struct Step {
  uint32_t delay_ms;  // Arduino ablaufDazu delay before this frame
  std::vector<uint8_t> frame;
};

inline std::vector<uint8_t> vp_write_frame(uint16_t vp, const std::vector<uint16_t> &words) {
  std::vector<uint8_t> f;
  f.reserve(6 + words.size() * 2);
  f.push_back(0xC6);
  f.push_back(0xA5);
  f.push_back((uint8_t)(1 + 2 + words.size() * 2));
  f.push_back(0x82);
  f.push_back(vp >> 8);
  f.push_back(vp & 0xFF);
  for (uint16_t w : words) {
    f.push_back(w >> 8);
    f.push_back(w & 0xFF);
  }
  return f;
}

inline std::vector<uint8_t> page_frame(uint16_t seite) {
  return {0xC6, 0xA5, 0x04, 0x80, 0x03, (uint8_t)(seite >> 8), (uint8_t)(seite & 0xFF)};
}

// Status poll: read `words` VPs starting at `vp` (bridge-initiated; the
// own-request filter consumes the reply, the frame observer still reports
// it). Frame shape parity with the Arduino bridge's own reads
// (eigene_seiten.h): C6 A5 04 83 <vp> <words> — len counts cmd+payload.
inline std::vector<uint8_t> vp_read_frame(uint16_t vp, uint8_t words) {
  return {0xC6, 0xA5, 0x04, 0x83, (uint8_t)(vp >> 8), (uint8_t)(vp & 0xFF), words};
}

// Maschine an/aus wie die Display-Tasten (zusatz.h maschineSchalten):
// Tastencode 1/0 auf VP 0x0000, dann Start-/Standby-Seite in der Sprache.
inline std::vector<Step> machine_steps(bool an, int sprache) {
  return {
      {0, vp_write_frame(0x0000, {(uint16_t)(an ? 1 : 0)})},
      {0, page_frame((uint16_t)(sprache + (an ? 1 : 0)))},
  };
}

// Uhr stellen wie ueber die Seite "Datum und Uhrzeit" (profile.h uhrStellen):
// Tastencode 23 -> Seite x57 -> Mainboard schreibt alte Werte -> 400 ms ->
// neu hinein (VP 0x002E: Stunde Minute Tag Monat Jahr) -> 150 ms -> OK.
// ClockTime statt fuenf nackter ints — keine Vertauschungsgefahr ueber
// clock_steps / uhr_stellen / Button hinweg.
struct ClockTime {
  int jahr = 0, monat = 0, tag = 0, stunde = 0, minute = 0;
};

inline std::vector<Step> clock_steps(int sprache, const ClockTime &zeit) {
  return {
      {0, vp_write_frame(0x0000, {23})},
      {0, page_frame((uint16_t)(sprache + 57))},
      {400,
       vp_write_frame(0x002E, {(uint16_t) zeit.stunde, (uint16_t) zeit.minute, (uint16_t) zeit.tag,
                               (uint16_t) zeit.monat, (uint16_t) zeit.jahr})},
      {150, vp_write_frame(0x0002, {1})},
  };
}

// Tastencode wie eine Beruehrung (Touch-Konfiguration): Code auf VP 0x0000,
// optional die Folgeseite (tasten.json folgeseite; -1 = nur der Code).
inline std::vector<Step> keypress_steps(int code, int page) {
  std::vector<Step> steps = {{0, vp_write_frame(0x0000, {(uint16_t)code})}};
  if (page >= 0)
    steps.push_back({0, page_frame((uint16_t)page)});
  return steps;
}

// Alarmtexte je Seite (zusatz.h alarmText); nullptr wenn keine Alarmseite.
inline const char *alarm_text_fuer_seite(int seite) {
  switch (seite % 100) {
    case 2: return "Ladezeit überschritten";
    case 3: return "Tank füllen";
    case 4: return "Fehler Sonde NTC";
    case 56: return "Wartung erforderlich";
    case 77: return "Kein volumetrisches Signal";
    case 89: return "Wasserfilter wechseln";
    case 91: return "Spülen abgebrochen";
  }
  return nullptr;
}

// ─── Maschinenzustand aus der Leitung ───────────────────────────────────────
// Fed with every decoded frame the relay sees (both directions; own-request
// replies included — the Arduino bridge's vpTabelle/Leitung work the same
// way). Getters mirror the Arduino helpers; stale values report NaN/-1.

class DuoMachineState {
 public:
  using Clock = std::function<uint32_t()>;
  void set_clock(Clock fn) {
    if (fn) clock_ = std::move(fn);
  }

  void feed(DuoRelay::Side source, const uint8_t *frame, size_t n);
  void tick();  // Shot- und Bereit-Zeitfenster; einmal je Loop-Durchlauf.

  // Statusblock VP 0x0050 (9 Worte; zusatz.h tempKaffee/tempService/…).
  float temp_kaffee() const { return status_aktuell() ? (float)(int16_t)status_word(3) : NAN; }
  float temp_service() const { return status_aktuell() ? (float)(int16_t)status_word(4) : NAN; }
  float druck_pumpe() const {
    return status_aktuell() ? status_word(kDruckPWort) / (float)kDruckPTeiler : NAN;
  }
  float druck_kessel() const {
    return status_aktuell() ? status_word(kDruckKWort) / (float)kDruckKTeiler : NAN;
  }

  std::string status_text() const;
  const char *alarm_text() const { return mainboard_lebt() && seite_ >= 0 ? alarm_text_fuer_seite(seite_) : nullptr; }
  bool machine_on() const { return mainboard_lebt() && !im_standby() && (seite_ >= 0 || tastenwert_ >= 0); }
  bool bereit() const { return nah_seit_ != 0 && clock_() - nah_seit_ > 60000; }
  bool shot_laeuft() const { return shot_; }
  // Gesamtbezuege der Maschine — NaN bis das Mainboard sie erstmals gemeldet
  // hat (VP 0x0082, Technikmenue; Parity ha_mqtt.h haZustand: null, nicht 0).
  float bezuege_maschine() const {
    return maschine_basis_ ? (float)(maschine_basis_ + bezuege_seit_basis_) : NAN;
  }
  float letzte_bezug_dauer() const { return letzte_dauer_; }
  int sprache() const { return seite_ >= 0 && seite_ < 300 ? (seite_ / 100) * 100 : 100; }

  // Druck-Worte und Teiler: Defaults der Arduino-Konfiguration (zusatz.h
  // Einstellungen: Wort 5 links /2, Wort 6 rechts /4; laut 14.bin vermutet).
  static constexpr int kDruckPWort = 5, kDruckKWort = 6;
  static constexpr uint16_t kDruckPTeiler = 2, kDruckKTeiler = 4;

 private:
  struct VpRecord {
    uint32_t ms = 0;
    std::vector<uint16_t> worte;
  };

  uint16_t wort(uint16_t vp) const {
    auto it = vps_.find(vp);
    return it != vps_.end() && !it->second.worte.empty() ? it->second.worte[0] : 0;
  }
  // Wort i des Statusblocks VP 0x0050 (0 = unbekannt).
  uint16_t status_word(int i) const {
    const VpRecord *r = vp_record(0x0050);
    return r && i < (int)r->worte.size() ? r->worte[i] : 0;
  }
  const VpRecord *vp_record(uint16_t vp) const {
    auto it = vps_.find(vp);
    return it != vps_.end() ? &it->second : nullptr;
  }
  void merke_vp(uint16_t vp, const uint8_t *d, size_t n) {
    if (n % 2) n -= 1;  // halbe Worte verwerfen
    VpRecord &e = vps_[vp];
    e.worte.clear();
    for (size_t i = 0; i + 1 < n; i += 2)
      e.worte.push_back((uint16_t)(d[i] << 8 | d[i + 1]));
    e.ms = clock_();
    // Gesamtbezuege: das Mainboard schreibt sie ins Technikmenue (shots.h).
    if (vp == 0x0082 && !e.worte.empty() && e.worte[0] && e.worte[0] != maschine_basis_ &&
        e.worte[0] >= maschine_basis_) {
      maschine_basis_ = e.worte[0];
      bezuege_seit_basis_ = 0;
    }
  }
  bool mainboard_lebt() const { return clock_() - zuletzt_mainboard_ms_ < 3000; }
  bool status_aktuell() const {
    const VpRecord *r = vp_record(0x0050);
    return r && clock_() - r->ms < 5000;
  }
  bool im_standby() const {
    return tastenwert_ >= 0 ? tastenwert_ == 0 : seite_ >= 0 && seite_ % 100 == 0;
  }
  void bereit_pruefe() {
    float t = temp_kaffee();
    uint16_t soll = wort(0x0060);
    int ziel = soll >= 85 && soll <= 100 ? soll : 93;
    bool nah = machine_on() && !std::isnan(t) && std::fabs(t - ziel) <= 1;
    if (!nah)
      nah_seit_ = 0;
    else if (!nah_seit_)
      nah_seit_ = clock_();
  }
  void shot_tick() {
    bool auf_ausgabe = mainboard_lebt() && seite_mb_ >= 0 && seite_mb_ % 100 == 6;
    if (!shot_ && auf_ausgabe) {
      shot_ = true;
      shot_start_ms_ = clock_();
      weg_seit_ms_ = 0;
      // Der Ausgabezaehler (VP 0x0059, Sekunden seit Start) laeuft mit jedem
      // Bezug neu — ein alter Wert soll keinen kurzen Bezug zaehlen lassen.
      vps_.erase(0x0059);
      return;
    }
    if (!shot_)
      return;
    if (auf_ausgabe) {
      weg_seit_ms_ = 0;
      return;
    }
    if (!weg_seit_ms_)
      weg_seit_ms_ = clock_();
    if (clock_() - weg_seit_ms_ <= 1500)
      return;
    // Ende (shots.h shotBeenden): endet 1,5 s nach Verlassen der
    // Ausgabe-Seite; Dauer aus dem Zaehlerwort, sonst vergangene Zeit;
    // unter 5 s ist Spuelen, nicht Bezug.
    shot_ = false;
    weg_seit_ms_ = 0;
    uint16_t zaehler = wort(0x0059);
    float dauer = zaehler ? (float)zaehler : (float)(clock_() - shot_start_ms_) / 1000.0f;
    if (dauer >= 5) {
      bezuege_seit_basis_++;
      letzte_dauer_ = dauer;
    }
  }

  Clock clock_ = [] { return 0u; };
  std::map<uint16_t, VpRecord> vps_;
  int32_t seite_ = -1;    // Seite, die das Display zeigt (Regler 0x03)
  int32_t seite_mb_ = -1; // Seite, die das Mainboard zuletzt wollte (Ausgabe x06)
  int32_t tastenwert_ = -1;
  uint32_t zuletzt_mainboard_ms_ = 0;
  uint32_t nah_seit_ = 0;
  bool shot_ = false;
  uint32_t shot_start_ms_ = 0, weg_seit_ms_ = 0;
  uint32_t maschine_basis_ = 0, bezuege_seit_basis_ = 0;
  float letzte_dauer_ = NAN;
};

inline void DuoMachineState::feed(DuoRelay::Side source, const uint8_t *frame, size_t n) {
  if (n < 5 || (frame[0] != 0xC6 && frame[0] != 0x5A) || frame[1] != 0xA5 || frame[2] + 3 != n)
    return;
  const uint8_t cmd = frame[3];
  if (source == DuoRelay::Side::kMainboard) {
    zuletzt_mainboard_ms_ = clock_();
    if (cmd == 0x80 && n >= 7 && frame[4] == 0x03) {
      // Seitenwechsel des Mainboards (0x80 Regler 0x03 an das Display).
      seite_ = seite_mb_ = (int16_t)(frame[5] << 8 | frame[6]);
    } else if (cmd == 0x82 && n >= 7) {
      merke_vp((uint16_t)(frame[4] << 8 | frame[5]), frame + 6, n - 6);
    }
  } else {
    if (cmd == 0x81 && n >= 8 && frame[4] == 0x03) {
      seite_ = (int16_t)(frame[6] << 8 | frame[7]);
    } else if (cmd == 0x83 && n >= 7) {
      uint16_t vp = (uint16_t)(frame[4] << 8 | frame[5]);
      uint8_t anz = frame[6];
      if (n >= 7 + (size_t)anz * 2) {
        merke_vp(vp, frame + 7, (size_t)anz * 2);
        if (vp == 0x0000 && anz >= 1)
          tastenwert_ = frame[7] << 8 | frame[8];
      }
    }
  }
  shot_tick();
  bereit_pruefe();
}

inline void DuoMachineState::tick() {
  shot_tick();
  bereit_pruefe();
}

inline std::string DuoMachineState::status_text() const {
  if (!mainboard_lebt())
    return "keine Verbindung";
  int b = seite_ >= 0 ? seite_ % 100 : -1;
  if (b == 90)
    return "startet";
  const char *a = alarm_text();
  if (a)
    return std::string("Alarm: ") + a;
  if (im_standby())
    return "Standby";
  if (b == 6)
    return "Ausgabe";
  return seite_ >= 0 || tastenwert_ >= 0 ? "an" : "unbekannt";
}

}  // namespace duo