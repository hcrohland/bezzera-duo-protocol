// Host test harness for the machine-state core (components/duo_bridge/
// duo_status.h, issue #15): VP 0x0050 status decode, Zustand/Alarm from the
// page, shot tracking over page x06, ready, shot counters, and the injection
// frame builders (Maschine an/aus, Uhr stellen, Tastencode). Driven by
// tests/test_duo_status.py; standalone:
//
//   g++ -std=c++17 -O1 duo_status_harness.cpp -I../../components/duo_bridge -o harness
//   ./harness
//
// Unit tests assert external behaviour only: what the state getters report
// and which bytes the injection builders produce. Non-zero exit on failure.
#include "duo_status.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

static int failures = 0;

#define CHECK(cond, ...)                 \
  do {                                  \
    if (!(cond)) {                      \
      failures++;                       \
      printf("FAIL %s:%d: ", __FILE__, __LINE__); \
      printf(__VA_ARGS__);              \
      printf("\n");                     \
    }                                   \
  } while (0)

static std::vector<uint8_t> hexes(const char *hex) {
  std::vector<uint8_t> out;
  size_t len = strlen(hex);
  for (size_t i = 0; i + 1 < len; i += 3)
    out.push_back((uint8_t)strtol(std::string(hex + i, 2).c_str(), nullptr, 16));
  return out;
}

static uint32_t g_now = 1000;
static uint32_t now() { return g_now; }

struct Rig {
  duo::DuoMachineState st;
  Rig() { st.set_clock(now); }
  void feedMainboard(const char *hex) {
    auto f = hexes(hex);
    st.feed(duo::DuoRelay::Side::kMainboard, f.data(), f.size());
  }
  void feedDisplay(const char *hex) {
    auto f = hexes(hex);
    st.feed(duo::DuoRelay::Side::kDisplay, f.data(), f.size());
  }
  void tick() { st.tick(); }
  void advance(uint32_t ms) { g_now += ms; }
};

// Frames (parity with the Arduino beobachte() decodes):
//   mainboard->display page:    C6 A5 05 80 03 <valH> <valL>
//   display->mainboard page:    C6 A5 05 81 03 01 <valH> <valL>
//   mainboard->display VP write: C6 A5 <len> 82 <vpH> <vpL> <words>
//   display->mainboard VP reply: C6 A5 <len> 83 <vpH> <vpL> <anz> <words>
static const char *PAGE_MB(int seite) {
  static char b[32];
  snprintf(b, sizeof b, "c6 a5 04 80 03 %02x %02x", (seite >> 8) & 0xFF, seite & 0xFF);
  return b;
}

static void test_status_decode() {
  Rig r;
  // VP 0x0050, 9 words: w3=93 (Kaffee), w4=110 (Service), w5=18 (Pumpe /2),
  // w6=40 (Kessel /4), plus filler.
  r.feedDisplay("c6 a5 16 83 00 50 09 00 01 00 02 00 03 00 5d 00 6e 00 12 00 28 00 07 00 08");
  CHECK(r.st.temp_kaffee() == 93.0f, "temp_kaffee %f != 93", r.st.temp_kaffee());
  CHECK(r.st.temp_service() == 110.0f, "temp_service %f != 110", r.st.temp_service());
  CHECK(r.st.druck_pumpe() == 9.0f, "druck_pumpe %f != 9", r.st.druck_pumpe());
  CHECK(r.st.druck_kessel() == 10.0f, "druck_kessel %f != 10", r.st.druck_kessel());
  // Stale after 5 s without a fresh reply (Arduino statusAktuell window).
  r.advance(5001);
  CHECK(std::isnan(r.st.temp_kaffee()), "temp_kaffee %f should be NaN when stale", r.st.temp_kaffee());
  CHECK(std::isnan(r.st.druck_pumpe()), "druck_pumpe should be NaN when stale");
}

static void test_status_text_and_alarm() {
  Rig r;  // fresh: no mainboard frame yet
  CHECK(r.st.status_text() == "keine Verbindung", "fresh status '%s'", r.st.status_text().c_str());
  r.feedMainboard(PAGE_MB(90));
  CHECK(r.st.status_text() == "startet", "seite 90 status '%s'", r.st.status_text().c_str());
  r.feedMainboard(PAGE_MB(103));
  CHECK(r.st.status_text() == "Alarm: Tank füllen", "seite 103 status '%s'", r.st.status_text().c_str());
  CHECK(r.st.alarm_text() != nullptr && std::string(r.st.alarm_text()) == "Tank füllen",
        "seite 103 alarm '%s'", r.st.alarm_text() ? r.st.alarm_text() : "");
  r.feedMainboard(PAGE_MB(100));
  CHECK(r.st.alarm_text() == nullptr, "seite 100 should have no alarm");
  CHECK(r.st.status_text() == "Standby", "seite 100 status '%s'", r.st.status_text().c_str());
  r.feedMainboard(PAGE_MB(106));
  CHECK(r.st.status_text() == "Ausgabe", "seite 106 status '%s'", r.st.status_text().c_str());
  r.feedMainboard(PAGE_MB(101));
  CHECK(r.st.status_text() == "an", "seite 101 status '%s'", r.st.status_text().c_str());
  // Language pages map to the same base page.
  r.feedMainboard(PAGE_MB(201));
  CHECK(r.st.status_text() == "an", "seite 201 status '%s'", r.st.status_text().c_str());
  CHECK(r.st.sprache() == 200, "sprache %d != 200", r.st.sprache());
  // Mainboard gone for >3 s: keine Verbindung wins over everything.
  r.advance(3001);
  CHECK(r.st.status_text() == "keine Verbindung", "stale status '%s'", r.st.status_text().c_str());
  CHECK(!r.st.machine_on(), "machine_on should be false when mainboard is gone");
}

static void test_machine_on_tastenwert() {
  Rig r;
  r.feedMainboard(PAGE_MB(101));
  CHECK(r.st.machine_on(), "machine should be on with page 101");
  // Tastencode 0 (Standby) beats the page (Arduino imStandby: tastenwert first).
  r.feedDisplay("c6 a5 06 83 00 00 01 00 00");
  CHECK(!r.st.machine_on(), "machine should be off with Tastencode 0");
  CHECK(r.st.status_text() == "Standby", "status '%s' != Standby", r.st.status_text().c_str());
  r.feedDisplay("c6 a5 06 83 00 00 01 00 01");
  CHECK(r.st.machine_on(), "machine should be on with Tastencode 1");
}

static void check_steps(const std::vector<duo::Step> &steps, const char *want) {
  // want: "delay|hex; delay|hex; …"
  std::string s = want;
  size_t i = 0, k = 0;
  while (i <= s.size()) {
    size_t sep = s.find(';', i);
    std::string tok = sep == std::string::npos ? s.substr(i) : s.substr(i, sep - i);
    if (tok.empty())
      break;
    if (k >= steps.size()) {
      CHECK(false, "only %zu steps, expected more", steps.size());
      return;
    }
    size_t bar = tok.find('|');
    uint32_t delay = (uint32_t)strtol(tok.substr(0, bar).c_str(), nullptr, 10);
    std::string hx = tok.substr(bar + 1);
    CHECK(steps[k].delay_ms == delay, "step %zu delay %u != %u", k, steps[k].delay_ms, delay);
    std::vector<uint8_t> want_f = hexes(hx.c_str());
    CHECK(steps[k].frame == want_f, "step %zu frame != %s", k, hx.c_str());
    k++;
    if (sep == std::string::npos)
      break;
    i = sep + 1;
  }
  CHECK(k == steps.size(), "got %zu steps, expected %zu", steps.size(), k);
}

static void test_injection_frames() {
  // Maschine ein: w 0x0000 1, p 101 (parity maschineSchalten).
  check_steps(duo::machine_steps(true, 100),
              "0|c6 a5 05 82 00 00 00 01; 0|c6 a5 04 80 03 00 65");
  // Maschine aus: w 0x0000 0, p 100.
  check_steps(duo::machine_steps(false, 100),
              "0|c6 a5 05 82 00 00 00 00; 0|c6 a5 04 80 03 00 64");
  // Uhr stellen (parity uhrStellen): code 23 -> Seite x57 -> 400 ms ->
  // w 0x002E (Stunde Minute Tag Monat Jahr) -> 150 ms -> OK (0x0002 = 1).
  check_steps(duo::clock_steps(100, {26, 12, 23, 14, 30}),
              "0|c6 a5 05 82 00 00 00 17; 0|c6 a5 04 80 03 00 9d; "
              "400|c6 a5 0d 82 00 2e 00 0e 00 1e 00 17 00 0c 00 1a; 150|c6 a5 05 82 00 02 00 01");
  // Tastencode only (no page): code 53.
  check_steps(duo::keypress_steps(53, -1), "0|c6 a5 05 82 00 00 00 35");
  // Tastencode + page.
  check_steps(duo::keypress_steps(53, 135),
              "0|c6 a5 05 82 00 00 00 35; 0|c6 a5 04 80 03 00 87");
  // Status poll (parity eigene_seiten.h eigeneSeitenLoop): C6 A5 04 83 <vp> <words>.
  std::vector<uint8_t> poll = duo::vp_read_frame(0x0050, 9);
  CHECK(poll == hexes("c6 a5 04 83 00 50 09"), "vp_read_frame != c6 a5 04 83 00 50 09");
}

static void test_shot_cycle() {
  Rig r;
  r.feedMainboard(PAGE_MB(101));  // mainboard alive, machine on
  r.feedMainboard(PAGE_MB(106));  // Ausgabe counter page -> shot starts
  r.tick();
  CHECK(r.st.shot_laeuft(), "shot should be running on page x06");
  // Duration word VP 0x0059 = 27 s (mainboard writes the counter).
  r.feedDisplay("c6 a5 06 83 00 59 01 00 1b");
  r.feedMainboard(PAGE_MB(101));  // leave the page
  r.tick();
  CHECK(r.st.shot_laeuft(), "shot should still run within the 1.5 s grace");
  r.advance(1501);
  r.tick();
  CHECK(!r.st.shot_laeuft(), "shot should have ended");
  CHECK(r.st.letzte_bezug_dauer() == 27.0f, "letzte_dauer %f != 27", r.st.letzte_bezug_dauer());
  // Parity (ha_mqtt.h haZustand): null — also NaN/unbekannt — bis die
  // Maschine die Gesamtzahl gemeldet hat (VP 0x0082, Technikmenue). Eine
  // erfundene 0 waere ein echter Messwert und verfaelscht total_increasing.
  CHECK(std::isnan(r.st.bezuege_maschine()), "bezuege %f should be NaN before basis is known",
        (double) r.st.bezuege_maschine());
  // Short dispense (< 5 s, no duration word): group rinse, not counted.
  r.feedMainboard(PAGE_MB(106));
  r.tick();
  r.feedMainboard(PAGE_MB(101));
  r.advance(1501);
  r.tick();
  CHECK(!r.st.shot_laeuft(), "short shot should have ended");
  CHECK(std::isnan(r.st.bezuege_maschine()), "short shot must not be counted");
  CHECK(r.st.letzte_bezug_dauer() == 27.0f, "short shot must not overwrite letzte_dauer");
  // Machine total counter: mainboard writes VP 0x0082 (Technikmenue).
  r.feedMainboard("c6 a5 05 82 00 82 04 d2");  // 1234
  CHECK(r.st.bezuege_maschine() == 1234.0f, "bezuege %f != 1234", (double) r.st.bezuege_maschine());
  r.feedMainboard(PAGE_MB(106));
  r.tick();
  r.feedDisplay("c6 a5 06 83 00 59 01 00 1b");
  r.feedMainboard(PAGE_MB(101));
  r.advance(1501);
  r.tick();
  CHECK(r.st.bezuege_maschine() == 1235.0f, "bezuege %f != 1235", (double) r.st.bezuege_maschine());
}

static void test_bereit() {
  Rig r;
  r.feedMainboard(PAGE_MB(101));
  r.feedMainboard("c6 a5 05 82 00 60 00 5d");  // Sollwert 93 (VP 0x0060)
  r.feedDisplay("c6 a5 16 83 00 50 09 00 00 00 00 00 00 00 5d 00 00 00 00 00 00 00 00 00 00");
  CHECK(!r.st.bereit(), "should not be ready immediately");
  // 61 s lang am Sollwert: das Mainboard pollt, die Bridge meldet Status —
  // durchhalten, damit der 60-s-Fenster-Zaehler nicht auf staleness faellt.
  for (int i = 0; i < 61; i++) {
    r.advance(1000);
    r.feedMainboard(PAGE_MB(101));
    r.feedDisplay("c6 a5 16 83 00 50 09 00 00 00 00 00 00 00 5d 00 00 00 00 00 00 00 00 00 00");
    r.tick();
  }
  CHECK(r.st.bereit(), "should be ready after 60 s at setpoint");
  // Away from the setpoint -> not ready.
  r.feedDisplay("c6 a5 16 83 00 50 09 00 00 00 00 00 00 00 60 00 00 00 00 00 00 00 00 00 00");  // 96 °C
  r.tick();
  CHECK(!r.st.bereit(), "should not be ready away from setpoint");
}

int main() {
  test_status_decode();
  test_status_text_and_alarm();
  test_machine_on_tastenwert();
  test_injection_frames();
  test_shot_cycle();
  test_bereit();
  if (failures) {
    printf("%d FAILUNGEN\n", failures);
    return 1;
  }
  printf("duo_status_harness: alle Tests ok\n");
  return 0;
}