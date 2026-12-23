// Host test harness for the pure protocol core (components/duo_bridge/
// duo_core.h, issue #13). Prior art: replay.cpp on branch probe/duo-probe.
// Built and driven by tests/test_duo_core.py; standalone:
//
//   g++ -std=c++17 -O1 duo_core_harness.cpp -I../../components/duo_bridge -o harness
//   ./harness                                  # synthetic byte-stream tests
//   ./harness replay --display A capture.log  # real sr2log capture log
//
// Unit tests assert external behaviour only: decoded frames and the bytes
// echoed to the far side. Non-zero exit on any failure.
// Replay mode prints key=value metrics plus one "frame" line per decoded
// frame (raw header byte, payload hex) and fails if the relay is not
// transparent on the capture.
#include "duo_core.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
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
  for (size_t i = 0; hex[i]; i += 3)
    out.push_back((uint8_t)strtol(std::string(hex + i, 2).c_str(), nullptr, 16));
  return out;
}

// ─── Unit tests ─────────────────────────────────────────────────────────────

static void test_frame_decode() {
  duo::DuoFrameSync sync;
  duo::FrameInfo info{};
  const std::vector<uint8_t> s = hexes("fd c6 a5 06 83 00 01 01 00 00 ab");
  const uint8_t *frame = nullptr;
  for (uint8_t b : s) {
    const uint8_t *f = sync.feed(b, &info);
    if (f) frame = f;
  }
  CHECK(frame != nullptr, "frame did not complete");
  if (frame) {
    CHECK(info.header == 0xC6, "header %02X != C6", info.header);
    CHECK(info.length == 6, "length %u != 6", info.length);
    const std::vector<uint8_t> want = hexes("83 00 01 01 00 00");
    CHECK(std::equal(want.begin(), want.end(), frame), "payload mismatch");
  }
  CHECK(sync.repaired() == 0, "repaired %u != 0", sync.repaired());
}

// Feeds a byte stream through the relay and collects what lands on the far
// side plus the decoded frames (raw wire bytes, original header included).
struct ArmedOverride {
  uint16_t vp, value;
  uint32_t replies;  // 0 = dauerhaft (never expires)
};

struct RelayRun {
  std::vector<uint8_t> to_mainboard, to_display;  // echoes, per far side
  std::vector<std::vector<uint8_t>> frames_display, frames_mainboard;
};

static RelayRun run_relay(duo::DuoRelay::Side side_of_stream, const std::vector<uint8_t> &stream,
                          std::initializer_list<ArmedOverride> overrides = {}) {
  RelayRun run;
  duo::DuoRelay relay;
  relay.set_byte_output([&](duo::DuoRelay::Side dest, const uint8_t *d, size_t n) {
    auto &out = dest == duo::DuoRelay::Side::kDisplay ? run.to_display : run.to_mainboard;
    out.insert(out.end(), d, d + n);
  });
  relay.set_frame_handler([&](duo::DuoRelay::Side src, const uint8_t *frame, size_t n, const duo::FrameInfo &) {
    (src == duo::DuoRelay::Side::kDisplay ? run.frames_display : run.frames_mainboard).emplace_back(frame, frame + n);
  });
  for (const auto &o : overrides) relay.arm_override(o.vp, o.value, o.replies);
  for (uint8_t b : stream) relay.feed(side_of_stream, b);
  return run;
}

static void test_header_candidates_and_repair() {
  // Display 2.2 speaks 5A A5; mainboard 2.1 glitches C6 to E2/E6 after a
  // pause. Decoded header is repaired (C6), the wire stays transparent.
  auto run = run_relay(
      duo::DuoRelay::Side::kDisplay,
      hexes("5a a5 04 82 00 01 02 03 e2 a5 04 82 00 01 02 03 e6 a5 04 82 00 01 02 03"));
  CHECK(run.to_mainboard == hexes("5a a5 04 82 00 01 02 03 e2 a5 04 82 00 01 02 03 e6 a5 04 82 00 01 02 03"),
        "glitched stream not echoed byte-identical");
  CHECK(run.frames_display.size() == 3, "frames %zu != 3", run.frames_display.size());
}

static void test_candidate_restart() {
  // A stray candidate byte before the real header must be echoed, not eaten.
  auto run = run_relay(duo::DuoRelay::Side::kDisplay, hexes("c6 c6 a5 04 82 00 01 02 03"));
  CHECK(run.to_mainboard == hexes("c6 c6 a5 04 82 00 01 02 03"), "candidate restart lost bytes");
  CHECK(run.frames_display.size() == 1, "frames %zu != 1", run.frames_display.size());
}

static void test_relay_transparency() {
  // No overrides armed: whatever goes in must come out on the far side,
  // in order, byte for byte — strays, frames, glitched headers alike.
  std::vector<uint8_t> stream = {0xFD};  // startup stray seen on the real line
  unsigned seed = 1;
  for (int i = 0; i < 64; i++) {
    seed = seed * 1103515245u + 12345u;
    uint8_t b = (seed >> 16) & 0xFF;
    stream.insert(stream.end(), {b, 0xA5, 0x04, 0x83, b, 0x00, 0x01, 0x00, 0x02});
    stream.push_back((seed >> 8) & 0xFF);
  }
  auto run = run_relay(duo::DuoRelay::Side::kDisplay, stream);
  CHECK(run.to_mainboard == stream, "relay not transparent");
  CHECK(run.to_display.empty(), "display side saw echo traffic");
}

static void test_override_rewrites_only_targeted_replies() {
  // Mode 0: arm VP 0x0001 = 0x02AA for 2 replies. Only display->mainboard
  // single-VP-read replies (C6 A5 06 83 vpH vpL 01 wH wL) for that VP get
  // rewritten; everything else passes through untouched.
  auto run = run_relay(
      duo::DuoRelay::Side::kDisplay,
      hexes("c6 a5 06 83 00 00 01 00 00 "  // other VP: untouched
            "c6 a5 06 83 00 01 01 00 05 "  // target reply 1 -> 02 AA
            "c6 a5 04 82 00 01 02 03 "     // write frame: untouched
            "c6 a5 06 83 00 01 01 00 06 "  // target reply 2 -> 02 AA
            "c6 a5 06 83 00 01 01 00 07"), // budget spent: untouched
      {ArmedOverride{0x0001, 0x02AA, 2}});
  auto out = run.to_mainboard;
  auto in = hexes("c6 a5 06 83 00 00 01 00 00 "
                  "c6 a5 06 83 00 01 01 00 05 "
                  "c6 a5 04 82 00 01 02 03 "
                  "c6 a5 06 83 00 01 01 00 06 "
                  "c6 a5 06 83 00 01 01 00 07");
  CHECK(out.size() == in.size(), "output length changed");
  if (out.size() == in.size()) {
    // Value bytes of the two targeted replies (frames at offsets 9 and 26).
    std::vector<std::pair<size_t, uint8_t>> rewritten = {{16, 0x02}, {17, 0xAA}, {33, 0x02}, {34, 0xAA}};
    for (size_t i = 0; i < out.size(); i++) {
      uint8_t want = in[i];
      for (auto [pos, val] : rewritten)
        if (i == pos) want = val;
      CHECK(out[i] == want, "byte %zu: %02X != %02X", i, out[i], want);
    }
  }
  CHECK(run.frames_mainboard.empty(), "display frames leaked to mainboard side echo");
}

static void test_override_display_bound_untouched() {
  // Override applies to display->mainboard only; the same reply heading to
  // the display (mainboard side) must not be rewritten.
  auto run = run_relay(duo::DuoRelay::Side::kMainboard, hexes("c6 a5 06 83 00 01 01 00 05"),
                       {ArmedOverride{0x0001, 0x02AA, 0}});
  CHECK(run.to_display == hexes("c6 a5 06 83 00 01 01 00 05"), "mainboard-side frame rewritten");
}

// ─── Replay mode: real capture logs (tools/sr2log.py output) ───────────────

static int hexVal(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

static const char *sideName(duo::DuoRelay::Side s) {
  return s == duo::DuoRelay::Side::kDisplay ? "display" : "mainboard";
}

// Feeds one sr2log capture through the relay; prints metrics. The channel
// mapped to --display carries display->mainboard traffic, the other one the
// reverse. Returns 0 when the relay was transparent on both channels.
static int replay(const char *path, char displayChannel) {
  std::ifstream in(path);
  if (!in) {
    fprintf(stderr, "cannot open %s\n", path);
    return 2;
  }
  duo::DuoRelay relay;
  std::map<duo::DuoRelay::Side, std::vector<uint8_t>> input, echoed;
  std::map<duo::DuoRelay::Side, unsigned> frames;
  std::map<duo::DuoRelay::Side, std::map<uint8_t, unsigned>> cmds;
  relay.set_byte_output([&](duo::DuoRelay::Side dest, const uint8_t *d, size_t n) {
    echoed[dest].insert(echoed[dest].end(), d, d + n);
  });
  relay.set_frame_handler([&](duo::DuoRelay::Side src, const uint8_t *frame, size_t n, const duo::FrameInfo &info) {
    frames[src]++;
    cmds[src][frame[3]]++;;
    printf("frame %s %02x", sideName(src), frame[0]);
    for (size_t i = 3; i < n; i++) printf(" %02x", frame[i]);
    (void)info;
    printf("\n");
  });
  std::string line;
  while (std::getline(in, line)) {
    if (line.empty() || line[0] == '#') continue;
    // "<millis> <channel> <hex ...>"
    size_t sp1 = line.find(' ');
    if (sp1 == std::string::npos || sp1 + 1 >= line.size()) continue;
    char channel = line[sp1 + 1];
    size_t sp2 = line.find(' ', sp1 + 1);
    if (sp2 == std::string::npos) continue;
    size_t pos = sp2 + 1;
    duo::DuoRelay::Side side = channel == displayChannel ? duo::DuoRelay::Side::kDisplay
                                                          : duo::DuoRelay::Side::kMainboard;
    for (size_t i = pos; i < line.size(); i++) {
      int hi = hexVal(line[i]);
      if (hi < 0) continue;
      if (i + 1 >= line.size() || hexVal(line[i + 1]) < 0) continue;
      uint8_t b = (uint8_t)(hi * 16 + hexVal(line[i + 1]));
      i++;
      input[side].push_back(b);
      relay.feed(side, b);
    }
  }
  relay.flush();
  int bad = 0;
  for (auto [side, bytes] : input) {
    duo::DuoRelay::Side far = side == duo::DuoRelay::Side::kDisplay ? duo::DuoRelay::Side::kMainboard
                                                                     : duo::DuoRelay::Side::kDisplay;
    bool ok = echoed[far] == bytes;
    printf("input %s %zu\n", sideName(side), bytes.size());
    printf("frames %s %u\n", sideName(side), frames[side]);
    printf("cmds %s", sideName(side));
    for (auto [c, n] : cmds[side]) printf(" %02x:%u", c, n);
    printf("\n");
    printf("repaired %s %u\n", sideName(side), relay.repaired(side));
    printf("echo %s %s\n", sideName(far), ok ? "ok" : "FAIL");
    if (!ok) bad = 1;
  }
  return bad;
}

int main(int argc, char **argv) {
  test_frame_decode();
  test_header_candidates_and_repair();
  test_candidate_restart();
  test_relay_transparency();
  test_override_rewrites_only_targeted_replies();
  test_override_display_bound_untouched();
  if (failures) {
    printf("%d failure(s)\n", failures);
    return 1;
  }
  printf("duo_core unit tests: OK\n");
  if (argc >= 2 && strcmp(argv[1], "replay") == 0) {
    char displayChannel = 'A';
    const char *path = nullptr;
    for (int a = 2; a < argc; a++) {
      if (!strcmp(argv[a], "--display") && a + 1 < argc) displayChannel = argv[++a][0];
      else path = argv[a];
    }
    if (!path) {
      fprintf(stderr, "usage: harness replay --display A|M capture.log\n");
      return 2;
    }
    return replay(path, displayChannel);
  }
  return 0;
}