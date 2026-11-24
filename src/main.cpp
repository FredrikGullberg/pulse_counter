// Single-channel pulse counter for ESP32-C3 SuperMini with 0.42" OLED
// Display handling (Adafruit SSD1306, 128x64 buffer with offset) taken from ESP32-C3-Weather
//
// One pulse = one rising edge on the input (GPIO3, pin labelled "3").

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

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
constexpr uint8_t PIN_IN    = 3;   // free pin, not a strapping pin
constexpr uint8_t PIN_RESET = 9;   // BOOT button resets the counter
constexpr uint32_t DISPLAY_PERIOD_MS = 50;

static volatile uint32_t pulseCount = 0;

void IRAM_ATTR onRise() {
    pulseCount++;                          // 32-bit write is atomic on the C3
}

// ---- Drawing ----
static void draw(uint32_t pulses) {
    char buf[16];
    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);

    // Header line (6x8 font)
    display.setTextSize(1);
    display.setCursor(X_OFFSET, Y_OFFSET);
    display.print("PULSES");

    // Large value, biggest text size that fits, right-aligned
    int n = snprintf(buf, sizeof buf, "%lu", (unsigned long)pulses);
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

    pinMode(PIN_IN, INPUT);                // external 10k/3k3 divider from 12 V, R2 sets low level
    pinMode(PIN_RESET, INPUT_PULLUP);

    Wire.begin(SDA_PIN, SCL_PIN);
    if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
        Serial.println("[SETUP] SSD1306 init failed");
        for (;;) delay(10);
    }

    attachInterrupt(digitalPinToInterrupt(PIN_IN), onRise, RISING);

    draw(0);
    Serial.println("[SETUP] Pulse counter started");
}

void loop() {
    static uint32_t lastDraw = 0;
    static uint32_t shownPulses = UINT32_MAX;

    if (digitalRead(PIN_RESET) == LOW) {   // reset with BOOT
        pulseCount = 0;
    }

    if (millis() - lastDraw >= DISPLAY_PERIOD_MS) {
        lastDraw = millis();

        uint32_t pulses = pulseCount;
        if (pulses != shownPulses) {
            draw(pulses);
            Serial.printf("pulses=%lu\n", (unsigned long)pulses);
            shownPulses = pulses;
        }
    }
}
