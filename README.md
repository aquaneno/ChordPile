# ChordPile – Akkordtrainer mit fünf OLEDs

Arduino-Projekt für einen klassischen ESP32 DevKit / ESP32-WROOM-32.
Fünf SSD1306-I²C-Displays mit **128 × 64 Pixeln** zeigen vier Akkorde und ein
Bedienmenü. Die OLEDs werden über einen TCA9548A getrennt angesprochen.
SSD1306-SPI-Displays, SH1106-Displays und 128×32-Displays benötigen Anpassungen.
Für einen ESP32-C3 oder ESP32-S3 müssen insbesondere die Pins geändert werden.

## Funktionsumfang

- Vier Akkorde in einer Endlosschleife, **ein Takt pro Akkord**.
- Sechs vorgegebene Progressionen; eigener Vorrat direkt im Sketch erweiterbar.
- Einstellbare 30–240 BPM, immer bezogen auf die Viertelnote.
- 4/4 oder 3/4; Viertelimpulse oder drei gleichmäßige Impulse pro Viertel.
- Aktueller Akkord: dauerhafter Außenrahmen und blinkender Innenrahmen.
- Pro Viertelschlag eine Punktgruppe; in der Triolenansicht drei Punkte pro Gruppe.
  Der gerade aktuelle Punkt ist ausgefüllt. Nur das aktive Display zählt mit.
- Optionaler hörbarer Klick mit passivem Piezo; Taktanfang, Viertel und
  Triolenunterteilung haben unterschiedliche Tonhöhen.
- Start/Stop und Einstellungen mit einem Drehencoder samt Drucktaster.
- Start nach dem Einschalten im gestoppten Zustand. Einstellungen liegen im RAM
  und gehen beim Ausschalten verloren.

„Drittelnoten“ werden hier als **Achteltriolen** interpretiert: drei Impulse
innerhalb einer Viertelnote. Die Taktart 3/4 ist zusätzlich auswählbar und zählt
drei Viertel pro Takt. Das sind zwei unterschiedliche musikalische Konzepte.
Bei 120 BPM dauert eine Viertel 500 ms, ein Triolenimpuls etwa 166,67 ms und
ein Akkord im 4/4-Takt zwei Sekunden. Eine „halbe Triolenunterteilung“ oder ein
Swing-Rhythmus ist nicht implementiert.

## Teile

- 1 × ESP32 DevKit mit ESP32-WROOM-32.
- 5 × SSD1306-OLED, I²C, 128×64, für 3,3-V-Versorgung geeignet.
- 1 × TCA9548A-I²C-Multiplexer-Breakout.
- 1 × mechanischer Quadratur-Drehencoder mit Taster, z. B. EC11/KY-040.
- Optional: kleiner **passiver Piezo**, 100–220 Ω Serienwiderstand.
- Stabile Versorgung; bei externem 3,3-V-Regler gemeinsame Masse herstellen.

## Verdrahtung

Die Pinbezeichnungen gelten für das klassische ESP32 DevKit.

| ESP32 | Anschluss |
|---|---|
| GPIO 21 | TCA9548A SDA, Steuerseite |
| GPIO 22 | TCA9548A SCL, Steuerseite |
| 3V3 | TCA9548A VIN sowie VCC der fünf OLEDs und Encoder-Modul |
| GND | Masse sämtlicher Bauteile |
| GPIO 32 | Encoder A / CLK |
| GPIO 33 | Encoder B / DT |
| GPIO 25 | Encoder SW, Taster schaltet nach GND |
| GPIO 26 | Über 100–220 Ω zum kleinen passiven Piezo; andere Seite GND |

| TCA9548A-Ausgang | Display | OLED-Anschluss |
|---|---|---|
| SD0 / SC0 | Akkord 1 | SDA / SCL |
| SD1 / SC1 | Akkord 2 | SDA / SCL |
| SD2 / SC2 | Akkord 3 | SDA / SCL |
| SD3 / SC3 | Akkord 4 | SDA / SCL |
| SD4 / SC4 | Auswahlmenü | SDA / SCL |

Alle OLEDs dürfen dieselbe Adresse **0x3C** haben: Es wird immer nur ein
Multiplexerkanal eingeschaltet. Die SDA-/SCL-Ausgänge der Kanäle nicht
untereinander verbinden. Kanäle 5–7 bleiben frei.

- TCA9548A A0, A1, A2 auf LOW/GND → Adresse **0x70**. Bei Breakouts mit
  vorhandenen Pulldowns ist keine zusätzliche Verbindung erforderlich.
- TCA9548A RST muss HIGH sein, über vorhandenen oder externen 10-kΩ-Pullup
  zu 3,3 V. Nicht offen lassen, falls dein Breakout keinen Pullup besitzt.
- SDA und SCL brauchen Pullups: auf der Steuerseite und auf jedem benutzten
  Ausgangskanal, jeweils nach 3,3 V. Häufig sind diese bereits auf den Modulen
  vorhanden. Falls nicht, mit z. B. 4,7 kΩ beginnen. Bereits vorhandene
  Widerstände und die gesamte Buskapazität bei der Dimensionierung beachten.
- Bei nacktem Encoder: gemeinsamer Anschluss und ein Tasteranschluss an GND;
  die anderen an die genannten GPIOs. Interne GPIO-Pullups sind aktiviert.
- Encoder-Module mit 3,3 V speisen, damit ihre Pullups keine 5 V an GPIOs legen.
- Die 3,3-V-Versorgung muss ESP32 **und fünf Displays** tragen können. Die
  Belastbarkeit des konkreten DevKit-Reglers prüfen; bei Bedarf externen Regler
  einsetzen. Geregelte Ausgänge nicht unkontrolliert parallel verbinden.
- Die direkte Piezo-Ansteuerung ist für einen kleinen kapazitiven Piezo gedacht.
  Für magnetische Buzzer oder Lautsprecher eine geeignete Treiberstufe verwenden.

## Arduino IDE

1. ESP32-Boardpaket von **Espressif Systems** im Boardverwalter installieren.
   Paket-URL bei Bedarf:
   https://espressif.github.io/arduino-esp32/package_esp32_index.json
2. Als Board **ESP32 Dev Module** und den passenden seriellen Port wählen.
3. Im Bibliotheksverwalter **Adafruit SSD1306** und **Adafruit GFX Library**
   installieren, einschließlich der angebotenen Abhängigkeit **Adafruit BusIO**.
4. `ChordPile/ChordPile.ino` öffnen. Die Datei `timing.h` muss im selben
   Sketchordner bleiben; die IDE zeigt sie als weiteren Tab an.
5. Pins, OLED-Adresse und Encoder-Konstanten am Anfang des Sketches prüfen.
6. Kompilieren und hochladen. Seriellen Monitor auf **115200 Baud** stellen.
7. Zum Start den Encoderknopf mindestens 700 ms gedrückt halten.

## Bedienung

| Aktion | Wirkung |
|---|---|
| Kurz drücken | Nächstes Menüfeld: Progression → BPM → Rhythmus → Ton |
| Drehen | Markiertes Feld ändern |
| Mindestens 700 ms halten | Starten bzw. stoppen |

Start beginnt bei Akkord 1, Zählzeit 1. Änderungen an Progression, Tempo oder
Rhythmus setzen ebenfalls auf Akkord 1 zurück; während der Wiedergabe läuft die
neue Einstellung sofort. Das Tonfeld beeinflusst nur den Klick. Das Tempo bleibt
im Triolenmodus gleich, die Zahl der visuellen und hörbaren Impulse verdreifacht
sich. Es gibt keinen Einzähltakt und keine Pause mit Fortsetzung an alter Position.

## Eigene Akkordfolgen

Im Array `PROGRESSIONS` steht pro Zeile ein Name mit genau vier Akkorden:

```cpp
{"Meine Folge", {"Dm7", "G7", "Cmaj7", "Am7"}},
```

Bezeichnungen am besten auf maximal sechs ASCII-Zeichen begrenzen. Das Menü hat
Platz für einen Progressionsnamen mit etwa 14 Zeichen. Die Anzahl der Folgen wird
automatisch berechnet. Internationales `B` entspricht deutschem `H`, `Bb` dem
deutschen `B`; frei gewählte Bezeichnungen sind ebenfalls möglich.

## Technik und Grenzen

Die Uhr berechnet ihre Position aus der absoluten Mikrosekundenzeit des ESP32.
Es werden keine gerundeten Wartezeiten aufsummiert; dadurch entsteht keine
fortschreitende Tempoabweichung durch Displaytransfers. Bei Verzögerungen springt
die Anzeige auf die richtige aktuelle Position, statt verpasste Klicks nachzuholen.
Nur eine geänderte Displayseite wird pro Schleifendurchlauf übertragen.

Die Ausgabe ist trotzdem ein Softwaremetronom: Ein Klick kann durch Loop- und
I²C-Laufzeiten um einige Millisekunden verspätet kommen. Mehrere OLEDs werden
nacheinander aktualisiert, nicht exakt gleichzeitig. Für Sample-genaues Audio
wäre ein separater Audio-/Timerpfad nötig. WLAN und Bluetooth werden nicht benutzt.

Beim Booten werden Multiplexer und alle fünf Displayadressen geprüft. Bei einem
fehlenden Display oder einem späteren I²C-Schreibfehler hält das Programm an und
meldet den Fehler seriell. Nach Beheben der Ursache ESP32 neu starten.

## Fehlersuche

| Symptom | Prüfung |
|---|---|
| `TCA9548A not found` | Versorgung, Steuer-SDA/SCL, A0–A2 und RST |
| `OLED not found; channel=N` | Kanal N (0–4), Versorgung, Adresse 0x3C/0x3D |
| Anzeige verschoben / falsche Pixel | Tatsächlich SSD1306 und 128×64? SH1106 ist ein anderer Controller |
| Drehrichtung falsch | `ENCODER_DIRECTION` von `1` auf `-1` setzen |
| Zwei Rastungen pro Änderung | `ENCODER_STEPS` ggf. von `4` auf `2` setzen |
| Zwei Änderungen pro Rastung | Übergänge pro Rastung prüfen und `ENCODER_STEPS` anpassen |
| Sporadische I²C-Fehler | Kurze Leitungen, Pullups, Versorgung; ggf. `I2C_HZ = 100000` |
| Kein Ton | Tonfeld AN, passiver Piezo, GPIO 26 und `USE_BUZZER` prüfen |

100 kHz verlängert die Displaytransfers und erhöht die möglichen Klickverzögerungen.

## Prüfung

Die zeitliche Positionsberechnung wird mit `tests/timing_test.cpp` auf dem Host
geprüft: 30–240 BPM, 3/4 und 4/4, Viertel und Triolen, Tick-/Taktgrenzen,
Akkordumlauf und Langzeitposition. Ausführen vom Projektordner:

```sh
g++ -std=c++11 -Wall -Wextra -Werror tests/timing_test.cpp -o /tmp/chordpile-timing-test
/tmp/chordpile-timing-test
```

Ein vollständiger Build gegen das ESP32-Boardpaket und ein Test an echter Hardware
konnten in dieser Umgebung nicht durchgeführt werden. Pinbelegung und
Encoder-Rastung müssen am konkreten Aufbau geprüft werden.

## Primärquellen

- Multiplexer-Pins und Pullups:
  https://learn.adafruit.com/adafruit-tca9548a-1-to-8-i2c-multiplexer-breakout/pinouts
- SSD1306 API und Framebuffer:
  https://adafruit.github.io/Adafruit_SSD1306/html/class_adafruit___s_s_d1306.html
- ESP32 Wire/I²C:
  https://docs.espressif.com/projects/arduino-esp32/en/latest/api/i2c.html
- ESP32 Arduino `tone()`-Implementierung:
  https://github.com/espressif/arduino-esp32/blob/master/cores/esp32/Tone.cpp
