#include <WiFi.h>
#include <Wire.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <Adafruit_AHTX0.h>

// Match ORBI's local settings; leave both boards blank for offline channel 1.
constexpr char WIFI_NAME[] = "";
constexpr char WIFI_PASS[] = "";
Adafruit_AHTX0 climate;
const uint8_t broadcast[] = {255,255,255,255,255,255};
const uint8_t lightAddr = 0x23;
bool climateReady, radioReady;

// All four fields are 32-bit on both ESP32 boards.
struct Packet { uint32_t tag; int32_t temp100, rh100, lux; };
static_assert(sizeof(Packet) == 16);

int32_t readLux() {
  Wire1.beginTransmission(lightAddr);
  Wire1.write(0x01);  // Power on the BH1750
  if (Wire1.endTransmission() != 0) return -1;
  Wire1.beginTransmission(lightAddr);
  Wire1.write(0x20);  // One high-resolution measurement
  if (Wire1.endTransmission() != 0) return -1;
  delay(185);
  if (Wire1.requestFrom(lightAddr, uint8_t(2)) != 2) return -1;
  int raw = Wire1.read() << 8;
  raw |= Wire1.read();
  return (raw * 5 + 3) / 6;
}

void setup() {
  Serial.begin(115200);
  Wire.begin(21, 22, 100000);
  Wire1.begin(25, 26, 100000);
  WiFi.mode(WIFI_STA);
  if (WIFI_NAME[0]) {
    WiFi.setAutoReconnect(true);
    WiFi.begin(WIFI_NAME, WIFI_PASS);
  }
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, broadcast, 6);
  peer.channel = 0;  // Current Wi-Fi channel
  peer.ifidx = WIFI_IF_STA;
  radioReady = (WIFI_NAME[0] || esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE) == ESP_OK) &&
               esp_now_init() == ESP_OK && esp_now_add_peer(&peer) == ESP_OK;
  if (!radioReady) Serial.println("Radio setup failed");
}

void loop() {
  Packet p = {0x44423032, INT32_MIN, -1, readLux()};
  if (!climateReady) climateReady = climate.begin(&Wire);
  sensors_event_t humidity, temperature;
  if (climateReady && climate.getEvent(&humidity, &temperature) &&
      isfinite(temperature.temperature) && isfinite(humidity.relative_humidity)) {
    p.temp100 = lroundf(temperature.temperature * 100);
    p.rh100 = lroundf(humidity.relative_humidity * 100);
  } else {
    climateReady = false;
  }
  if (WIFI_NAME[0] && WiFi.status() != WL_CONNECTED) {
    Serial.println("Waiting for configured Wi-Fi; check SSID/password");
  } else if (radioReady && esp_now_send(broadcast, (const uint8_t*)&p, sizeof(p)) != ESP_OK)
    Serial.println("Send queue error");
  Serial.printf("T x100=%ld  RH x100=%ld  lux=%ld\n",
                (long)p.temp100, (long)p.rh100, (long)p.lux);
  delay(2000);
}
