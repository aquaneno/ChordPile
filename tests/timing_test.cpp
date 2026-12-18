#include "../ChordPile/timing.h"
#include <cassert>
#include <iostream>

int main() {
  for (uint16_t bpm = 30; bpm <= 240; ++bpm) {
    for (uint8_t beats : {3, 4}) {
      for (uint8_t sub : {1, 3}) {
        const uint64_t rate = bpm * sub;
        for (uint64_t tick = 0; tick < 2000; ++tick) {
          const uint64_t boundary = (tick * 60000000ULL + rate - 1) / rate;
          Position p = positionAt(boundary, bpm, beats, sub);
          assert(p.tick == tick);
          assert(p.chord == (tick / (beats * sub)) % 4);
          assert(p.beat == (tick / sub) % beats);
          assert(p.subdivision == tick % sub);
          assert(p.flash);
          if (tick) assert(positionAt(boundary - 1, bpm, beats, sub).tick == tick-1);
          const uint64_t halfway = boundary + 30000000ULL / rate;
          assert(!positionAt(halfway, bpm, beats, sub).flash);
        }
        const uint64_t afterWeek = 7ULL * 24 * 3600 * 1000000;
        Position p = positionAt(afterWeek, bpm, beats, sub);
        assert(p.tick == 7ULL * 24 * 60 * bpm * sub);
        assert(p.chord < 4 && p.beat < beats && p.subdivision < sub);
      }
    }
  }
  assert(positionAt(1999999,120,4,1).chord == 0);
  assert(positionAt(2000000,120,4,1).chord == 1);
  assert(positionAt(8000000,120,4,1).chord == 0);
  assert(positionAt(1500000,120,3,1).chord == 1);
  assert(positionAt(166666,120,4,3).subdivision == 0);
  assert(positionAt(166667,120,4,3).subdivision == 1);
  std::cout << "PASS: all tempos, rhythms, tick boundaries and long-term positions\n";
}
