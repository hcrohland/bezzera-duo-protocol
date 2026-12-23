// PROTOTYPE — host replay harness for the desk probe (issue #4).
// Throwaway. Feeds real capture lines (tools/sr2log.py output:
// "<millis> <A|B> <hex ...>") through DuoFrameSync and prints what the
// parser makes of them. Build: g++ -std=c++17 -O2 replay.cpp -o replay
// Run: ./replay boot.log neukabel.log ...
#include "duo_frame.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>

int main(int argc, char **argv) {
  if (argc < 2) {
    fprintf(stderr, "usage: replay <sniffer-log>...\n");
    return 2;
  }
  for (int a = 1; a < argc; a++) {
    std::ifstream in(argv[a]);
    if (!in) {
      fprintf(stderr, "cannot open %s\n", argv[a]);
      return 1;
    }
    DuoFrameSync sync;
    unsigned frames = 0, bytes = 0, cmdCount[256] = {0};
    std::string line;
    while (std::getline(in, line)) {
      if (line.empty() || line[0] == '#') continue;
      // "<millis> <channel> <hex...>" — hex bytes may be space separated
      size_t pos = 0;
      for (int f = 0; f < 2; f++) {
        size_t sp = line.find(' ', pos);
        if (sp == std::string::npos) { pos = std::string::npos; break; }
        pos = sp + 1;
      }
      if (pos == std::string::npos) continue;
      // decode hex from pos
      auto hexVal = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
      };
      for (size_t i = pos; i < line.size(); i++) {
        int hi = hexVal(line[i]);
        if (hi < 0) continue;
        if (i + 1 >= line.size() || hexVal(line[i + 1]) < 0) continue;
        uint8_t b = (uint8_t)(hi * 16 + hexVal(line[i + 1]));
        i++;
        bytes++;
        DuoFrameInfo info{};
        const uint8_t *frame = sync.feed(b, &info);
        if (frame) {
          cmdCount[frame[0]]++;  // payload starts with the DGUS command byte
          if (frames < 8) {
            printf("%s: frame #%u kopf=%02X len=%u data:", argv[a], frames, info.kopf, info.len);
            for (uint8_t k = 0; k < info.len && k < 12; k++) printf(" %02X", frame[k]);
            printf("\n");
          }
          frames++;
        }
      }
    }
    printf("%s: %u bytes, %u frames, repaired=%u\n", argv[a], bytes, frames, sync.repaired());
    for (int c = 0; c < 256; c++)
      if (cmdCount[c]) printf("  cmd %02X: %u\n", c, cmdCount[c]);
  }
  return 0;
}