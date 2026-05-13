// =========================================================================
// ESP32-S3 Eurorack Internet Radio Module
//
// Streams an internet radio station over WiFi and outputs the decoded audio
// through an I2S DAC. A CV input selects between stations from stations.h.
//
// --- Hardware -------------------------------------------------------------
// MCU:      ESP32-S3 (e.g. ESP32-S3 DevKitC-1, 8 MB PSRAM strongly preferred
//           - MP3/AAC decoding without PSRAM is tight).
// DAC:      PCM5102A line-level I2S DAC breakout (SCK pin tied to GND so
//           the DAC generates its own system clock internally).
// Audio:    DAC output (~2 Vpp ground-referenced) -> AC-coupling cap ->
//           TL072 non-inverting op-amp with gain ~2.5x running on +/-12V
//           rail to reach the standard Eurorack 10 Vpp line level. Add a
//           1k series resistor on the output and protection diodes to the
//           rails.
// CV in:    0-5V (clipped) -> 1:1.65 voltage divider (e.g. 33k/22k) to
//           land in the ESP32 ADC 0-3.3V range, with a 1N4148 clamp to
//           3.3V and another to GND, and a 100nF cap to ground for noise
//           rejection. Wired to GPIO 4 (ADC1_CH3).
// (Optional) Trigger in on GPIO 9 to randomise station; tact switch on
// GPIO 0 (BOOT) to step forward; status LED on GPIO 8.
//
// --- I2S pin assignments (change to match your wiring) --------------------
//   BCLK  -> GPIO 5
//   LRCK  -> GPIO 6
//   DOUT  -> GPIO 7
//
// --- Library dependency ---------------------------------------------------
// "ESP32-audioI2S" by schreibfaul1
//   https://github.com/schreibfaul1/ESP32-audioI2S
// Install via the Arduino IDE Library Manager, or as a PlatformIO lib.
// Tested against v3.0.x on Arduino-ESP32 core 2.0.14+.
// =========================================================================

#include <Arduino.h>
#include <WiFi.h>
#include <Audio.h>
#include "stations.h"

// ---- Pin map ------------------------------------------------------------
static constexpr int PIN_I2S_BCLK = 5;
static constexpr int PIN_I2S_LRC  = 6;
static constexpr int PIN_I2S_DOUT = 7;

static constexpr int PIN_CV_IN    = 4;   // ADC1_CH3
static constexpr int PIN_LED      = 8;
static constexpr int PIN_BTN_NEXT = 0;   // BOOT button on most dev kits

// ---- CV behaviour -------------------------------------------------------
// 12-bit ADC, 0..4095. With the recommended divider the usable CV range
// (0..5V) maps to roughly 0..4095 already; tweak CV_MIN / CV_MAX to taste.
static constexpr int CV_MIN = 80;     // ignore noise around 0V
static constexpr int CV_MAX = 4000;   // headroom under 3.3V rail
// Hysteresis as a fraction of one "slot" so the station doesn't chatter
// at boundaries when the CV sits on a transition.
static constexpr float CV_HYSTERESIS = 0.25f;

static constexpr uint32_t CV_POLL_MS = 25;
static constexpr uint32_t SETTLE_MS  = 200;   // CV must stay put this long
                                              // before we switch station

// ---- Globals ------------------------------------------------------------
Audio audio;
int currentStation = -1;
int pendingStation = -1;
uint32_t pendingSince = 0;
uint32_t lastPoll = 0;
bool lastBtn = HIGH;

// ------------------------------------------------------------------------
static void connectWiFi() {
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    Serial.print("WiFi");
    while (WiFi.status() != WL_CONNECTED) {
        digitalWrite(PIN_LED, !digitalRead(PIN_LED));
        delay(250);
        Serial.print('.');
    }
    digitalWrite(PIN_LED, HIGH);
    Serial.printf(" connected, IP=%s\n", WiFi.localIP().toString().c_str());
}

static void playStation(int idx) {
    if (idx < 0 || idx >= (int)kNumStations) return;
    const Station& s = kStations[idx];
    Serial.printf("[radio] -> %d: %s  (%s%s)\n", idx, s.name, s.host, s.path);
    audio.stopSong();
    audio.connecttohost(s.host, s.port, s.path);
    currentStation = idx;
}

// Map ADC reading to a station index, clamped to [0, kNumStations-1].
static int cvToStation(int adc) {
    if (adc <= CV_MIN) return 0;
    if (adc >= CV_MAX) return kNumStations - 1;
    const float norm = float(adc - CV_MIN) / float(CV_MAX - CV_MIN);
    int idx = int(norm * kNumStations);
    if (idx >= (int)kNumStations) idx = kNumStations - 1;
    return idx;
}

// Same mapping, but only return a new index if we've moved at least
// CV_HYSTERESIS past the boundary away from `current`.
static int cvToStationHyst(int adc, int current) {
    if (current < 0) return cvToStation(adc);
    const float slot = float(CV_MAX - CV_MIN) / float(kNumStations);
    const float low  = CV_MIN + (current      - CV_HYSTERESIS) * slot;
    const float high = CV_MIN + (current + 1 + CV_HYSTERESIS) * slot;
    if (adc >= low && adc < high) return current;
    return cvToStation(adc);
}

// ------------------------------------------------------------------------
void setup() {
    Serial.begin(115200);
    delay(50);

    pinMode(PIN_LED, OUTPUT);
    pinMode(PIN_BTN_NEXT, INPUT_PULLUP);

    analogReadResolution(12);
    // 0-3.3V range; 11dB attenuation is the default for full-scale on S3.
    analogSetPinAttenuation(PIN_CV_IN, ADC_11db);

    connectWiFi();

    audio.setPinout(PIN_I2S_BCLK, PIN_I2S_LRC, PIN_I2S_DOUT);
    audio.setVolume(21);          // 0..21, 21 = unity for the library
    audio.setBufsize(-1, 300000); // generous PSRAM-backed buffer

    const int idx0 = cvToStation(analogRead(PIN_CV_IN));
    playStation(idx0);
}

// ------------------------------------------------------------------------
void loop() {
    // Audio decoding pump - must be called often.
    audio.loop();

    const uint32_t now = millis();

    // --- CV polling ------------------------------------------------------
    if (now - lastPoll >= CV_POLL_MS) {
        lastPoll = now;
        const int adc = analogRead(PIN_CV_IN);
        const int wanted = cvToStationHyst(adc, currentStation);
        if (wanted != currentStation) {
            if (wanted != pendingStation) {
                pendingStation = wanted;
                pendingSince   = now;
            } else if (now - pendingSince >= SETTLE_MS) {
                playStation(wanted);
                pendingStation = -1;
            }
        } else {
            pendingStation = -1;
        }
    }

    // --- Manual next-station button (debounced on release) --------------
    const bool btn = digitalRead(PIN_BTN_NEXT);
    if (lastBtn == HIGH && btn == LOW) {
        const int next = (currentStation + 1) % kNumStations;
        playStation(next);
    }
    lastBtn = btn;

    // --- Reconnect WiFi if we drop --------------------------------------
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[wifi] lost connection, reconnecting...");
        connectWiFi();
        playStation(currentStation < 0 ? 0 : currentStation);
    }
}

// ---- ESP32-audioI2S informational callbacks (optional) ------------------
void audio_info(const char* info)         { Serial.printf("[audio] %s\n", info); }
void audio_showstation(const char* info)  { Serial.printf("[station] %s\n", info); }
void audio_showstreamtitle(const char* i) { Serial.printf("[title] %s\n", i); }
void audio_eof_stream(const char* info)   { Serial.printf("[eof] %s\n", info);
                                            playStation(currentStation); }
