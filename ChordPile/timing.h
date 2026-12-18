#pragma once
#include <stdint.h>

struct Position {
  uint64_t tick;
  uint8_t chord, beat, subdivision;
  bool flash;
};

// BPM always means quarter notes per minute. Absolute time prevents drift.
inline Position positionAt(uint64_t elapsedUs, uint16_t bpm,
                           uint8_t beatsPerBar, uint8_t subdivisions) {
  const uint64_t scaled = elapsedUs * bpm * subdivisions;
  const uint64_t tick = scaled / 60000000ULL;
  const uint64_t tickUs = 60000000ULL / (bpm * subdivisions);
  const uint64_t pulseUs = tickUs / 3 < 65000 ? tickUs / 3 : 65000;
  const uint64_t phaseUs = (scaled % 60000000ULL) / (bpm * subdivisions);
  return {tick, uint8_t((tick / (beatsPerBar * subdivisions)) % 4),
          uint8_t((tick / subdivisions) % beatsPerBar),
          uint8_t(tick % subdivisions), phaseUs < pulseUs};
}
