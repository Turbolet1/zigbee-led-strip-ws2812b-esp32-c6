/*
 * LiteLED PARLIO test for ESP32-C6 + WS2811 addressable RGB strip.
 *
 * Hardware under test:
 *   ESP32-C6 GPIO20 -> CD74HCT244E pin 11 (2A0)
 *   CD74HCT244E pin 9 (2Y0) -> LED strip DIN
 *   CD74HCT244E pin 19 (2OE) -> GND (enabled)
 *   CD74HCT244E pin 20 -> +5V, pin 10 -> GND
 *   ESP32, buffer and 12V strip supply must share GND.
 *
 * Target: Arduino-ESP32 core 3.3.12, LiteLED 3.3.1.
 * Driver: LiteLEDpio (ESP32-C6 PARLIO TX + GDMA).
 *
 * This is a standalone hardware test. It does not start Zigbee and does not
 * modify the main controller firmware.
 */

#include <Arduino.h>
#include <LiteLED.h>

static constexpr uint8_t LED_DATA_GPIO = 20;
static constexpr size_t LED_COUNT = 97;
static constexpr uint8_t TEST_BRIGHTNESS = 48;  // deliberately conservative

// WorldSemi WS281x timing profile; GRB is the default, set explicitly below.
LiteLEDpio strip(LED_STRIP_WS281XV7, false);

static crgb_t hsvToRgb(uint8_t hue) {
  const uint8_t region = hue / 43;
  const uint8_t remainder = (hue - region * 43) * 6;
  const uint8_t p = 0;
  const uint8_t q = 255 - remainder;
  const uint8_t t = remainder;

  uint8_t r, g, b;
  switch (region) {
    case 0: r = 255; g = t;   b = p;   break;
    case 1: r = q;   g = 255; b = p;   break;
    case 2: r = p;   g = 255; b = t;   break;
    case 3: r = p;   g = q;   b = 255; break;
    case 4: r = t;   g = p;   b = 255; break;
    default:r = 255; g = p;   b = q;   break;
  }
  return ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
}

static void showSolid(const char *name, crgb_t color) {
  Serial.printf("Pattern: %s\n", name);
  strip.fill(color);
  const esp_err_t err = strip.show();
  if (err != ESP_OK) {
    Serial.printf("show() failed: %s (%d)\n", esp_err_to_name(err), err);
  }
}

static void showRainbowFrame(uint8_t offset) {
  for (size_t i = 0; i < LED_COUNT; ++i) {
    const uint8_t hue = offset + (uint8_t)((i * 256U) / LED_COUNT);
    strip.setPixel(i, hsvToRgb(hue));
  }
  const esp_err_t err = strip.show();
  if (err != ESP_OK) {
    Serial.printf("Rainbow show() failed: %s (%d)\n", esp_err_to_name(err), err);
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);

  Serial.println();
  Serial.println("ESP32-C6 LiteLED PARLIO / WS2811 test");
  Serial.printf("LiteLED version: %s\n", LITELED_VERSION_STR);
  Serial.printf("GPIO: %u, LEDs: %u, driver: PARLIO\n",
                LED_DATA_GPIO, (unsigned)LED_COUNT);

  if (!LiteLEDpio::isGpioAvailable(LED_DATA_GPIO)) {
    Serial.println("ERROR: selected GPIO is already claimed.");
    while (true) delay(1000);
  }

  esp_err_t err = strip.begin(LED_DATA_GPIO, LED_COUNT);
  if (err != ESP_OK || !strip.isValid()) {
    Serial.printf("ERROR: begin() failed: %s (%d)\n", esp_err_to_name(err), err);
    while (true) delay(1000);
  }

  err = strip.setOrder(ORDER_GRB);
  if (err != ESP_OK) {
    Serial.printf("ERROR: setOrder() failed: %s (%d)\n", esp_err_to_name(err), err);
    while (true) delay(1000);
  }

  strip.brightness(TEST_BRIGHTNESS);
  strip.clear(true);

  Serial.println("Initialization successful.");
  Serial.println("Running red, green, blue, white, then rainbow.");
}

void loop() {
  showSolid("RED",   0xFF0000);
  delay(1500);

  showSolid("GREEN", 0x00FF00);
  delay(1500);

  showSolid("BLUE",  0x0000FF);
  delay(1500);

  showSolid("WHITE", 0xFFFFFF);
  delay(1500);

  Serial.println("Pattern: RAINBOW (8 seconds)");
  const uint32_t started = millis();
  uint8_t offset = 0;
  while (millis() - started < 8000) {
    showRainbowFrame(offset++);
    delay(25);
  }

  showSolid("BLACK", 0x000000);
  delay(1000);
}
