// Quadrature pulse counter (A/B) for ESP32-C3 SuperMini with 0.42" OLED
// Display handling (Adafruit SSD1306, 128x64 buffer with offset) taken from ESP32-C3-Weather
//
// One pulse = full cycle from idle state AB=00 back to AB=00:
//   up:   A rise, B rise, A fall, B fall  (+1)
//   down: B rise, A rise, B fall, A fall  (-1)
// Incomplete cycles (direction reversal, bounce) are not counted.

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "soc/gpio_reg.h"

// ---- Display (same as ESP32-C3-Weather) ----
#define SDA_PIN  5
#define SCL_PIN  6
#define X_OFFSET 28
#define Y_OFFSET 24
#define SCREEN_W 128
#define SCREEN_H 64
#define VIS_W    72   // visible area
#define VIS_H    40

Adafruit_SSD1306 display(SCREEN_W, SCREEN_H, &Wire, -1);

// ---- Inputs ----
constexpr uint8_t PIN_A     = 3;   // free pin, not a strapping pin
constexpr uint8_t PIN_B     = 4;   // free pin, not a strapping pin
constexpr uint8_t PIN_RESET = 9;   // BOOT button resets the counter
constexpr uint32_t DISPLAY_PERIOD_MS = 50;

// ---- Quadrature decoding ----
// index = (previous AB << 2) | current AB, where AB = (A << 1) | B
// +1 = step in A-leads direction, -1 = step in B-leads direction
// 0  = no change or invalid transition (both channels changed at once)
DRAM_ATTR static const int8_t QDEC[16] = {
     0, -1, +1,  0,
    +1,  0,  0, -1,
    -1,  0,  0, +1,
     0, +1, -1,  0
};

static volatile int32_t  pulseCount = 0;   // completed full cycles, signed
static volatile int32_t  edgeCount  = 0;   // raw net edge count (debug)
static volatile uint32_t errorCount = 0;   // invalid transitions (missed edges)
static volatile uint8_t  lastState  = 0;
static int8_t cycleEdges = 0;              // net edges since last idle state (ISR only)
static bool   cycleValid = false;          // false until first idle state, or after an error
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;

static inline uint8_t IRAM_ATTR readAB() {
    uint32_t in = REG_READ(GPIO_IN_REG);   // read both pins in one access
    return (((in >> PIN_A) & 1u) << 1) | ((in >> PIN_B) & 1u);
}

void IRAM_ATTR onEdge() {
    portENTER_CRITICAL_ISR(&mux);
    uint8_t s = readAB();
    if (s != lastState) {
        int8_t d = QDEC[(lastState << 2) | s];
        if (d) {
            edgeCount  += d;
            cycleEdges += d;
        } else {
            errorCount++;                  // missed edge, cycle cannot be trusted
            cycleValid = false;
        }

        if (s == 0) {                      // back in idle state: evaluate the cycle
            if (cycleValid) {
                if (cycleEdges == 4)       pulseCount++;
                else if (cycleEdges == -4) pulseCount--;
            }
            cycleEdges = 0;
            cycleValid = true;
        }
        lastState = s;
    }
    portEXIT_CRITICAL_ISR(&mux);
}

// ---- Drawing ----
static void draw(int32_t pulses, uint32_t errs) {
    char buf[16];
    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);

    // Header line (6x8 font)
    display.setTextSize(1);
    display.setCursor(X_OFFSET, Y_OFFSET);
    display.print("PULSER");
    if (errs) {
        int n = snprintf(buf, sizeof buf, "E%lu", (unsigned long)errs);
        display.setCursor(X_OFFSET + VIS_W - n * 6, Y_OFFSET);
        display.print(buf);
    }

    // Large value, biggest text size that fits, right-aligned
    int n = snprintf(buf, sizeof buf, "%ld", (long)pulses);
    uint8_t size = 3;                      // 18x24 px per character
    while (size > 1 && n * 6 * size > VIS_W) size--;
    display.setTextSize(size);
    display.setCursor(X_OFFSET + VIS_W - n * 6 * size,
                      Y_OFFSET + VIS_H - 8 * size);
    display.print(buf);

    display.display();
}

// ---- Setup / loop ----
void setup() {
    Serial.begin(115200);

    pinMode(PIN_A, INPUT);                 // external 10k/3k3 divider from 12 V, R2 sets low level
    pinMode(PIN_B, INPUT);
    pinMode(PIN_RESET, INPUT_PULLUP);

    Wire.begin(SDA_PIN, SCL_PIN);
    if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
        Serial.println("[SETUP] SSD1306 init misslyckades");
        for (;;) delay(10);
    }

    lastState = readAB();
    cycleValid = (lastState == 0);         // only count cycles that start in idle state
    attachInterrupt(digitalPinToInterrupt(PIN_A), onEdge, CHANGE);
    attachInterrupt(digitalPinToInterrupt(PIN_B), onEdge, CHANGE);

    draw(0, 0);
    Serial.println("[SETUP] Pulsräknare startad");
}

void loop() {
    static uint32_t lastDraw = 0;
    static int32_t  shownPulses = INT32_MIN;
    static uint32_t shownErrs = UINT32_MAX;

    if (digitalRead(PIN_RESET) == LOW) {   // reset with BOOT
        portENTER_CRITICAL(&mux);
        pulseCount = 0;
        edgeCount  = 0;
        errorCount = 0;
        portEXIT_CRITICAL(&mux);
    }

    if (millis() - lastDraw >= DISPLAY_PERIOD_MS) {
        lastDraw = millis();

        portENTER_CRITICAL(&mux);
        int32_t  pulses = pulseCount;
        int32_t  edges  = edgeCount;
        uint32_t errs   = errorCount;
        portEXIT_CRITICAL(&mux);

        if (pulses != shownPulses || errs != shownErrs) {
            draw(pulses, errs);
            Serial.printf("pulser=%ld flanker=%ld fel=%lu\n",
                          (long)pulses, (long)edges, (unsigned long)errs);
            shownPulses = pulses;
            shownErrs = errs;
        }
    }
}
