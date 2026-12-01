// Single-channel pulse counter for ESP32-C3 SuperMini with 0.42" OLED
// Display handling (Adafruit SSD1306, 128x64 buffer with offset) taken from ESP32-C3-Weather
//
// One pulse = one rising edge on the input (GPIO3, pin labelled "3").
// BOOT button: short click toggles LED blink on pulse (default off),
//              long press resets the counter.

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

// ---- Pins ----
constexpr uint8_t PIN_IN     = 3;   // free pin, not a strapping pin
constexpr uint8_t PIN_BUTTON = 9;   // BOOT button, active low
constexpr uint8_t PIN_LED    = 8;   // onboard blue LED
constexpr bool    LED_ACTIVE_LOW = true;

// ---- Timing ----
constexpr uint32_t DISPLAY_PERIOD_MS = 50;
constexpr uint32_t LED_ON_MS         = 30;    // LED flash length per pulse
constexpr uint32_t DEBOUNCE_MS       = 30;
constexpr uint32_t LONG_PRESS_MS     = 1000;  // hold this long to reset the counter

static volatile uint32_t pulseCount = 0;
static bool ledEnabled = false;             // default off

void IRAM_ATTR onRise() {
    pulseCount++;                          // 32-bit write is atomic on the C3
}

static void setLed(bool on) {
    digitalWrite(PIN_LED, (on != LED_ACTIVE_LOW) ? HIGH : LOW);
}

// ---- Drawing ----
static void draw(uint32_t pulses) {
    char buf[16];
    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);

    // Header line (6x8 font), "LED" marker at the right when blinking is enabled
    display.setTextSize(1);
    display.setCursor(X_OFFSET, Y_OFFSET);
    display.print("PULSES");
    if (ledEnabled) {
        display.setCursor(X_OFFSET + VIS_W - 3 * 6, Y_OFFSET);
        display.print("LED");
    }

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

// ---- Button: short click toggles LED, long press resets counter ----
static bool handleButton() {
    static bool     stable = HIGH;         // debounced level
    static bool     lastRaw = HIGH;
    static uint32_t lastChange = 0;
    static uint32_t pressedAt = 0;
    static bool     longDone = false;
    bool changed = false;

    bool raw = digitalRead(PIN_BUTTON);
    uint32_t now = millis();
    if (raw != lastRaw) {
        lastRaw = raw;
        lastChange = now;
    }

    if (now - lastChange >= DEBOUNCE_MS && raw != stable) {
        stable = raw;
        if (stable == LOW) {               // pressed
            pressedAt = now;
            longDone = false;
        } else if (!longDone) {            // released before long press
            ledEnabled = !ledEnabled;
            if (!ledEnabled) setLed(false);
            Serial.printf("[BUTTON] LED blink %s\n", ledEnabled ? "on" : "off");
            changed = true;
        }
    }

    if (stable == LOW && !longDone && now - pressedAt >= LONG_PRESS_MS) {
        longDone = true;                   // reset once per press
        pulseCount = 0;
        Serial.println("[BUTTON] Counter reset");
        changed = true;
    }
    return changed;
}

// ---- Setup / loop ----
void setup() {
    Serial.begin(115200);

    pinMode(PIN_IN, INPUT);                // external 10k/3k3 divider from 12 V, R2 sets low level
    pinMode(PIN_BUTTON, INPUT_PULLUP);
    pinMode(PIN_LED, OUTPUT);
    setLed(false);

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
    static uint32_t lastSeen = 0;
    static uint32_t ledOffAt = 0;
    static bool     ledOn = false;
    bool forceDraw = handleButton();

    // LED flash on new pulses
    uint32_t pulses = pulseCount;
    uint32_t now = millis();
    if (pulses != lastSeen) {
        bool newPulse = pulses > lastSeen; // no flash on counter reset
        lastSeen = pulses;
        if (ledEnabled && newPulse) {
            setLed(true);
            ledOn = true;
            ledOffAt = now + LED_ON_MS;
        }
    }
    if (ledOn && (int32_t)(now - ledOffAt) >= 0) {
        setLed(false);
        ledOn = false;
    }

    if (forceDraw || now - lastDraw >= DISPLAY_PERIOD_MS) {
        lastDraw = now;
        if (forceDraw || pulses != shownPulses) {
            draw(pulses);
            if (pulses != shownPulses) {
                Serial.printf("pulses=%lu\n", (unsigned long)pulses);
            }
            shownPulses = pulses;
        }
    }
}
