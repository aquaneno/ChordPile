/* ChordPile: ESP32 Dev Module or NodeMCU ESP8266, 5 x SSD1306, TCA9548A.
 * Libraries: Adafruit SSD1306, Adafruit GFX Library (incl. BusIO).
 * Short press: next menu field. Rotate: edit. Hold 700 ms: start/stop.
 * One chord per bar. Start or a timing/progression change restarts at bar 1.
 */
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "board_config.h"
#include "timing.h"

constexpr bool USE_BUZZER = true;
constexpr int ENCODER_DIRECTION = 1; // Set -1 to reverse rotation.
constexpr int ENCODER_STEPS = 4; // Quadrature transitions per detent; often 2 or 4.
constexpr uint8_t MUX_ADDR = 0x70, OLED_ADDR = 0x3C;
constexpr uint32_t I2C_HZ = 400000;
constexpr uint8_t DISPLAY_COUNT = 5;

struct Progression { const char *name; const char *chords[4]; };
const Progression PROGRESSIONS[] = {
  {"Pop C",       {"C", "G", "Am", "F"}},
  {"Pop G",       {"G", "D", "Em", "C"}},
  {"Jazz C",      {"Dm7", "G7", "Cmaj7", "Am7"}},
  {"Jazz F",      {"Gm7", "C7", "Fmaj7", "D7"}},
  {"Minor Am",    {"Am", "F", "C", "G"}},
  {"Blues Turn",  {"C7", "A7", "Dm7", "G7"}}
};
constexpr int PROGRESSION_COUNT = sizeof(PROGRESSIONS) / sizeof(PROGRESSIONS[0]);
struct Rhythm { const char *name; uint8_t beats, subdivisions; };
const Rhythm RHYTHMS[] = {
  {"4/4 Viertel", 4, 1}, {"4/4 Triolen", 4, 3},
  {"3/4 Viertel", 3, 1}, {"3/4 Triolen", 3, 3}
};

Adafruit_SSD1306 displays[DISPLAY_COUNT] = {
  Adafruit_SSD1306(128,64,&Wire,-1,I2C_HZ,I2C_HZ),
  Adafruit_SSD1306(128,64,&Wire,-1,I2C_HZ,I2C_HZ),
  Adafruit_SSD1306(128,64,&Wire,-1,I2C_HZ,I2C_HZ),
  Adafruit_SSD1306(128,64,&Wire,-1,I2C_HZ,I2C_HZ),
  Adafruit_SSD1306(128,64,&Wire,-1,I2C_HZ,I2C_HZ)
};
uint8_t sent[DISPLAY_COUNT][1024] = {};
uint8_t flushCursor = 0;
int progression = 0, rhythm = 0, field = 0;
uint16_t bpm = 100;
bool soundEnabled = true, running = false, redraw = true;
uint64_t elapsedUs = 0, lastTick = UINT64_MAX;
uint32_t previousMicros = 0;
bool lastFlash = false;
Position pos = {0,0,0,0,false};

#if defined(ARDUINO_ARCH_ESP32)
portMUX_TYPE encoderMux = portMUX_INITIALIZER_UNLOCKED;
#endif
volatile int32_t encoderTransitions = 0;
volatile uint8_t encoderPrevious = 0;
// Mutable storage keeps the lookup in RAM for the ESP8266 interrupt handler.
static volatile int8_t encoderTable[16] = {0,-1,1,0, 1,0,0,-1, -1,0,0,1, 0,1,-1,0};

void CHORDPILE_ISR_ATTR encoderISR() {
  // Gray-code lookup rejects illegal transitions and cancels contact bounce.
#if defined(ARDUINO_ARCH_ESP32)
  portENTER_CRITICAL_ISR(&encoderMux);
#endif
  const uint8_t state = (digitalRead(ENC_A) << 1) | digitalRead(ENC_B);
  encoderTransitions += encoderTable[(encoderPrevious << 2) | state];
  encoderPrevious = state;
#if defined(ARDUINO_ARCH_ESP32)
  portEXIT_CRITICAL_ISR(&encoderMux);
#endif
}

bool selectDisplay(uint8_t channel) {
  Wire.beginTransmission(MUX_ADDR);
  Wire.write(uint8_t(1U << channel)); // Exactly one channel: no address collision.
  return Wire.endTransmission() == 0;
}

bool devicePresent(uint8_t address) {
  Wire.beginTransmission(address);
  return Wire.endTransmission() == 0;
}

void fatal(const char *message, int channel) {
  Serial.printf("ERROR: %s; channel=%d\n", message, channel);
  if (USE_BUZZER) noTone(BUZZER_PIN);
  // Deliberately halt rather than run with an incomplete chord display.
  while (true) delay(1000);
}

// Send only one changed 128-byte page per loop, not all five framebuffers.
// A page takes roughly 4 ms at 400 kHz; the clock is serviced between pages.
void flushOnePage() {
  for (uint8_t scan = 0; scan < 40; ++scan) {
    uint8_t index = (flushCursor + scan) % 40;
    uint8_t screen = index / 8, page = index % 8;
    uint8_t *source = displays[screen].getBuffer() + page * 128;
    uint8_t *previous = sent[screen] + page * 128;
    if (memcmp(source, previous, 128) == 0) continue;
    bool ok = selectDisplay(screen);
    if (ok) {
      const uint8_t commands[] = {0x00, 0x21, 0, 127, 0x22, page, page};
      Wire.beginTransmission(OLED_ADDR);
      Wire.write(commands, sizeof(commands));
      ok = Wire.endTransmission() == 0;
    }
    for (uint8_t offset = 0; ok && offset < 128; offset += 16) {
      Wire.beginTransmission(OLED_ADDR);
      Wire.write(0x40);
      Wire.write(source + offset, 16);
      ok = Wire.endTransmission() == 0;
    }
    if (ok) memcpy(previous, source, 128); // Failed writes remain dirty for retry.
    else {
      // A disconnected display can stretch bus time: stop the metronome.
      running = false;
      fatal("I2C display write failed", screen);
    }
    flushCursor = (index + 1) % 40;
    return;
  }
}

void resetTransport() {
  previousMicros = micros();
  elapsedUs = 0;
  lastTick = UINT64_MAX;
  pos = {0,0,0,0,false};
  if (USE_BUZZER) noTone(BUZZER_PIN);
  redraw = true;
}

void updateClock() {
  if (!running) return;
  const Rhythm &r = RHYTHMS[rhythm];
  const uint32_t now = micros();
  // Unsigned subtraction yields the interval even across a micros() rollover.
  elapsedUs += uint32_t(now - previousMicros);
  previousMicros = now;
  pos = positionAt(elapsedUs, bpm, r.beats, r.subdivisions);
  if (pos.tick != lastTick) {
    // After a stall, play the current tick only, never a burst of missed ticks.
    if (USE_BUZZER && soundEnabled) {
      const bool beat = pos.subdivision == 0;
      const uint16_t pitch = beat ? (pos.beat == 0 ? 2200 : 1500) : 950;
      tone(BUZZER_PIN, pitch, beat ? 25 : 12);
    }
    lastTick = pos.tick;
    redraw = true;
  }
  if (pos.flash != lastFlash) { lastFlash = pos.flash; redraw = true; }
}

void handleEncoder() {
  int32_t steps;
#if defined(ARDUINO_ARCH_ESP32)
  portENTER_CRITICAL(&encoderMux);
#else
  noInterrupts();
#endif
  steps = encoderTransitions / ENCODER_STEPS;
  encoderTransitions -= steps * ENCODER_STEPS;
#if defined(ARDUINO_ARCH_ESP32)
  portEXIT_CRITICAL(&encoderMux);
#else
  interrupts();
#endif
  steps *= ENCODER_DIRECTION;
  if (!steps) return;
  if (field == 0) {
    progression = ((progression + steps) % PROGRESSION_COUNT + PROGRESSION_COUNT) % PROGRESSION_COUNT;
    resetTransport();
  } else if (field == 1) {
    int next = constrain(int(bpm) + int(steps), 30, 240);
    if (next != bpm) { bpm = next; resetTransport(); }
  } else if (field == 2) {
    rhythm = ((rhythm + steps) % 4 + 4) % 4;
    resetTransport();
  } else {
    soundEnabled = !soundEnabled;
    if (!soundEnabled && USE_BUZZER) noTone(BUZZER_PIN);
  }
  redraw = true;
}

void handleButton() {
  static bool rawPrevious = HIGH, stable = HIGH, held = false;
  static uint32_t changedAt = 0, pressedAt = 0;
  const uint32_t now = millis();
  const bool raw = digitalRead(ENC_SW);
  if (raw != rawPrevious) { rawPrevious = raw; changedAt = now; }
  if (now - changedAt >= 25 && stable != raw) {
    stable = raw;
    if (stable == LOW) { pressedAt = now; held = false; }
    else if (!held) { field = (field + 1) % 4; redraw = true; }
  }
  if (stable == LOW && !held && now - pressedAt >= 700) {
    held = true;
    running = !running;
    resetTransport();
  }
}

void renderChords() {
  const Rhythm &r = RHYTHMS[rhythm];
  for (uint8_t i = 0; i < 4; ++i) {
    auto &d = displays[i];
    const bool active = running && i == pos.chord;
    d.clearDisplay();
    d.setTextColor(SSD1306_WHITE);
    d.setTextSize(1);
    d.setCursor(8,6); d.printf("TAKT %u    %u/4", i+1, r.beats);
    const char *chord = PROGRESSIONS[progression].chords[i];
    // Fit extended names like Cmaj7 without clipping.
    const uint8_t size = strlen(chord) <= 4 ? 4 : 3;
    d.setTextSize(size);
    d.setCursor((128 - int(strlen(chord)) * 6 * size) / 2, 21);
    d.print(chord);
    if (active) {
      d.drawRect(0,0,128,64,SSD1306_WHITE); // Continuous position marker.
      if (pos.flash) d.drawRect(2,2,124,60,SSD1306_WHITE);
    }
    // Beat groups, each containing one quarter-dot or three triplet-dots.
    for (uint8_t b = 0; b < r.beats; ++b) {
      const int center = (b+1)*128/(r.beats+1);
      for (uint8_t s = 0; s < r.subdivisions; ++s) {
        const int x = center + (r.subdivisions == 3 ? (int(s)-1)*7 : 0);
        const bool current = active && b == pos.beat && s == pos.subdivision;
        if (current) d.fillCircle(x,56,2,SSD1306_WHITE);
        else d.drawCircle(x,56,2,SSD1306_WHITE);
      }
    }
  }
}

void renderMenu() {
  auto &d = displays[4];
  d.clearDisplay(); d.setTextSize(1); d.setTextColor(SSD1306_WHITE);
  d.setCursor(0,0); d.print(running ? "ChordPile  LAEUFT" : "ChordPile  STOP");
  d.drawFastHLine(0,10,128,SSD1306_WHITE);
  for (int row = 0; row < 4; ++row) {
    d.setCursor(0,14+row*12); d.print(field == row ? ">" : " ");
    if (row == 0) d.printf("Prog: %s", PROGRESSIONS[progression].name);
    if (row == 1) d.printf("BPM:  %u", bpm);
    if (row == 2) d.print(RHYTHMS[rhythm].name);
    if (row == 3) d.printf("Ton:  %s", soundEnabled ? "AN" : "AUS");
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(ENC_A, INPUT_PULLUP); pinMode(ENC_B, INPUT_PULLUP);
  pinMode(ENC_SW, BUTTON_PIN_MODE);
  encoderPrevious = (digitalRead(ENC_A) << 1) | digitalRead(ENC_B);
  attachInterrupt(digitalPinToInterrupt(ENC_A), encoderISR, CHANGE);
  attachInterrupt(digitalPinToInterrupt(ENC_B), encoderISR, CHANGE);
  if (USE_BUZZER) { pinMode(BUZZER_PIN, OUTPUT); digitalWrite(BUZZER_PIN, LOW); }
#if defined(ARDUINO_ARCH_ESP32)
  if (!Wire.begin(SDA_PIN, SCL_PIN, I2C_HZ)) fatal("I2C init failed", -1);
  Wire.setTimeOut(20);
#else
  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.setClock(I2C_HZ);
#endif
  if (!devicePresent(MUX_ADDR)) fatal("TCA9548A not found at 0x70", -1);
  for (uint8_t i = 0; i < DISPLAY_COUNT; ++i) {
    if (!selectDisplay(i) || !devicePresent(OLED_ADDR)) fatal("OLED not found", i);
    if (!displays[i].begin(SSD1306_SWITCHCAPVCC, OLED_ADDR, false, false))
      fatal("OLED buffer allocation failed", i);
    displays[i].setTextWrap(false);
    displays[i].clearDisplay();
    displays[i].display(); // Initial known empty hardware state; transport stopped.
  }
  Serial.println("ChordPile ready. Short press: menu; hold: start/stop.");
  resetTransport();
}

void loop() {
  handleEncoder();
  handleButton();
  updateClock();
  if (redraw) { renderChords(); renderMenu(); redraw = false; }
  flushOnePage();
  delay(1); // Let the Arduino core service background work.
}
