// LevelGuage BLE firmware: MPU6050 angles over Bluetooth LE, plus an optional "iOS mode"
// Wi-Fi hotspot with a web page for iPhones (which cannot install the Android app).
// Protocol: see ../PROTOCOL.md
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <ESPmDNS.h>
#include <NimBLEDevice.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <Wire.h>
#include <esp_mac.h>
#ifdef OTA_ENABLED
#include <Update.h>
#include <esp_ota_ops.h>
#include <sdkconfig.h>
#endif

#include "board.h"
#include "van_images.h"
#include "web_page.h"

extern "C" int ble_store_clear(void);  // NimBLE: erase every stored bond

#define SERVICE_UUID "8049a5e9-c276-46f4-aa35-135125375f5f"
#define ANGLES_UUID  "4fd818f1-7bc1-48b6-8ed8-e88b4ec88467"
#define CONFIG_UUID  "ddd32991-d620-4b2a-a727-7bacbb48c976"
#define COMMAND_UUID "8b135ebc-3fb6-4319-9765-e1f87c5be80a"
#define PIN_UUID     "88c63ed6-c8bc-4b63-97f6-0d7e5197cc1c"

constexpr uint32_t SAMPLE_INTERVAL_MS = 200;  // 5 Hz
constexpr uint8_t CMD_ZERO_NOW = 0x01;
constexpr uint8_t CMD_CLEAR_ZERO = 0x02;
constexpr uint32_t RESET_HOLD_MS = 10000;     // hold BOOT this long for a factory reset
constexpr uint32_t TAP_MAX_MS = 500;          // a press shorter than this is a tap
constexpr uint32_t DOUBLE_TAP_GAP_MS = 700;   // two taps this close together toggle iOS mode
constexpr uint32_t DEBOUNCE_MS = 30;
constexpr char MDNS_NAME[] = "level";         // http://level.local

// Wire format of the config characteristic (little-endian, ESP32 is LE).
struct __attribute__((packed)) Config {
  uint16_t rollZone;    // centidegrees
  uint16_t pitchZone;   // centidegrees
  uint16_t wheelbase;   // cm
  uint16_t drawbar;     // cm
  uint8_t mount;        // 0 flat, 1 upright (lid to front/rear), 2 upright (lid to side)
  uint8_t ios;          // 1 = iOS mode: Wi-Fi hotspot + web page, alongside Bluetooth
};
constexpr size_t CONFIG_V1_SIZE = 8;  // older apps write 8 bytes (no mount)
constexpr size_t CONFIG_V2_SIZE = 9;  // then 9 (no iOS mode)

Adafruit_MPU6050 mpu;
Preferences prefs;
Config config = {50, 50, 237, 400, 0, 0};
float rollOffset = 0, pitchOffset = 0;  // degrees
bool mpuOk = false;
uint32_t pin = 0;                  // 6-digit pairing PIN, unique per device
uint32_t unbondAt = 0;             // when to drop bonds/clients after a PIN change (0 = never)
NimBLEServer *server = nullptr;
WebServer web(80);
bool wifiOn = false;
uint32_t wifiApplyAt = 0;          // when loop() should start/stop Wi-Fi to match config.ios
bool haveAngles = false;
int16_t lastAngles[2] = {0, 0};    // latest corrected roll, pitch in centidegrees

NimBLECharacteristic *anglesChar, *configChar;

// Raw (uncorrected) angles in degrees. Returns false if the sensor read fails.
bool readRaw(float &roll, float &pitch) {
  if (!mpuOk) return false;
  sensors_event_t a, g, t;
  if (!mpu.getEvent(&a, &g, &t)) return false;
  const float ax = a.acceleration.x, ay = a.acceleration.y, az = a.acceleration.z;
  float rollRad, pitchRad;
  if (config.mount == 0) {
    // Flat: Z up, X along the van.
    rollRad = atan2(ay, az);
    pitchRad = atan2(-ax, sqrt(ay * ay + az * az));
  } else {
    // Upright (FRONT arrow up): the board's X axis runs front-to-back, so X is vertical and
    // Y and Z are the horizontal ones. The sign of X does not matter (fabs); the app's reverse
    // switches fix the direction of roll/pitch.
    const float up = fabs(ax);
    if (config.mount == 1) {  // lid to the front/rear: Z along the van, Y across it
      rollRad = atan2(ay, up);
      pitchRad = atan2(az, up);
    } else {  // lid to a side: Y along the van, Z across it
      rollRad = atan2(az, up);
      pitchRad = atan2(ay, up);
    }
  }
  roll = rollRad * 180.0 / PI;
  pitch = pitchRad * 180.0 / PI;
  return true;
}

bool validPin(uint32_t p) { return p >= 100000 && p <= 999999; }

// The factory PIN is chosen once, at random, on the very first start, so every device has its
// own. It lives in its own namespace, which a factory reset never erases: the reset only clears
// "levelguage", so the PIN falls back to the factory PIN. A PIN set from the app is kept in
// "levelguage" and overrides it until the next reset.
uint32_t factoryPin() {
  Preferences f;
  f.begin("factory", false);
  uint32_t p = f.getUInt("pin", 0);
  if (!validPin(p)) {
    // Boards flashed before the factory namespace existed keep the PIN they already use.
    p = prefs.getUInt("pin", 0);
    if (!validPin(p)) p = 100000 + esp_random() % 900000;
    f.putUInt("pin", p);
  }
  f.end();
  return p;
}

void loadPin() {
  const uint32_t factory = factoryPin();
  pin = prefs.getUInt("pin", 0);
  if (!validPin(pin)) pin = factory;
  NimBLEDevice::setSecurityPasskey(pin);
  Serial.printf("Factory PIN: %06u\n", (unsigned)factory);
}

// Erase every bond in one go. NimBLEDevice::deleteAllBonds() deletes bond by bond and was seen
// to fail with no phone connected, leaving the old bond in place.
bool clearBonds() {
  int rc = ble_store_clear();
  Serial.printf("Bonds cleared (rc %d), %d bond(s) left\n", rc, NimBLEDevice::getNumBonds());
  return rc == 0;
}

void factoryReset() {
  Serial.println("Factory reset: erasing settings and bonds, PIN back to the factory PIN");
  for (int i = 0; i < 20; i++) {  // fast LED blink as feedback
#if LED_PIN >= 0
    digitalWrite(LED_PIN, i % 2);
#endif
    delay(60);
  }
  prefs.clear();
  clearBonds();
  Serial.flush();
  ESP.restart();
}

void saveConfig() { prefs.putBytes("config", &config, sizeof(config)); }
void saveOffsets() {
  prefs.putFloat("rollOff", rollOffset);
  prefs.putFloat("pitchOff", pitchOffset);
}

// Validates and stores a new config, from Bluetooth or the web page. Returns false (and keeps
// the old one) if any value is out of range.
bool applyConfig(const Config &n) {
  // Sanity limits: zones up to 10 deg, lengths up to 20 m.
  if (n.rollZone > 1000 || n.pitchZone > 1000 || n.wheelbase > 2000 || n.drawbar > 2000 || n.mount > 2 ||
      n.ios > 1) {
    configChar->setValue((uint8_t *)&config, sizeof(config));  // revert to stored value
    return false;
  }
  const bool mountChanged = n.mount != config.mount;
  if (n.ios != config.ios) wifiApplyAt = millis() + 500;  // let the reply go out first
  config = n;
  saveConfig();
  configChar->setValue((uint8_t *)&config, sizeof(config));
  if (mountChanged) {  // old zero offsets no longer mean anything
    rollOffset = pitchOffset = 0;
    saveOffsets();
  }
  return true;
}

class ConfigCallbacks : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic *c, NimBLEConnInfo &) override {
    NimBLEAttValue v = c->getValue();
    if (v.size() != sizeof(Config) && v.size() != CONFIG_V2_SIZE && v.size() != CONFIG_V1_SIZE) {
      c->setValue((uint8_t *)&config, sizeof(config));  // ignore malformed writes
      return;
    }
    Config n = config;  // a shorter write from an older app keeps the stored mount / iOS mode
    memcpy(&n, v.data(), v.size());
    applyConfig(n);
  }
};

void zeroNow() {
  float r, p;
  if (readRaw(r, p)) {
    rollOffset = r;
    pitchOffset = p;
    saveOffsets();
  }
}

void clearZero() {
  rollOffset = pitchOffset = 0;
  saveOffsets();
}

// Write-only: a new 6-digit PIN (uint32, little-endian). Bonds are dropped shortly afterwards,
// from loop(), so the write is acknowledged first and every phone has to pair again.
class PinCallbacks : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic *c, NimBLEConnInfo &) override {
    NimBLEAttValue v = c->getValue();
    if (v.size() != 4) return;
    uint32_t n;
    memcpy(&n, v.data(), 4);
    if (!validPin(n)) return;
    pin = n;
    prefs.putUInt("pin", pin);
    NimBLEDevice::setSecurityPasskey(pin);
    unbondAt = millis() + 500;
    if (unbondAt == 0) unbondAt = 1;
  }
};

class CommandCallbacks : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic *c, NimBLEConnInfo &) override {
    NimBLEAttValue v = c->getValue();
    if (v.size() != 1) return;
    switch (v.data()[0]) {
      case CMD_ZERO_NOW: zeroNow(); break;
      case CMD_CLEAR_ZERO: clearZero(); break;
    }
  }
};

class ServerCallbacks : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer *, NimBLEConnInfo &info) override {
    Serial.printf("Client connected: %s\n", info.getAddress().toString().c_str());
  }
  // Pairing finished. Anything that did not end up encrypted and authenticated (passkey
  // entered) is dropped, so nothing is exposed over an unsecured link.
  void onAuthenticationComplete(NimBLEConnInfo &info) override {
    if (!info.isEncrypted() || !info.isAuthenticated()) {
      Serial.println("Pairing failed, disconnecting");
      NimBLEDevice::getServer()->disconnect(info.getConnHandle());
    } else {
      Serial.printf("Encrypted with %s, %d bond(s) stored\n", info.isBonded() ? "a bond" : "no bond", NimBLEDevice::getNumBonds());
    }
  }
  void onDisconnect(NimBLEServer *, NimBLEConnInfo &, int reason) override {
    Serial.printf("Client disconnected (reason %d)\n", reason);
    NimBLEDevice::startAdvertising();  // allow reconnect
  }
};

// ---- iOS mode: Wi-Fi hotspot and web page ----

// Hotspot name ends with the last bytes of the MAC, so two vans side by side differ.
String hotspotName() {
  uint8_t mac[6];
  esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP);
  char ssid[20];
  snprintf(ssid, sizeof(ssid), "LevelGuage-%02X%02X", mac[4], mac[5]);
  return ssid;
}

// The Wi-Fi password is the pairing PIN typed twice (WPA2 needs at least 8 characters).
String hotspotPassword() {
  char pass[13];
  snprintf(pass, sizeof(pass), "%06u%06u", (unsigned)pin, (unsigned)pin);
  return pass;
}

#ifdef OTA_ENABLED
// ---- Over-the-air firmware update, through the iOS-mode web page ----
// The flash holds two app slots. An upload goes into the idle one and only becomes the boot
// slot once the whole image has been checked. The bootloader's rollback is on: a new firmware
// starts "pending", and unless it has run OTA_HEALTH_MS without a reset (see loop()) the
// bootloader goes back to the previous one.
constexpr uint32_t OTA_HEALTH_MS = 30000;
String otaError;           // set when the current upload failed
uint32_t otaRestartAt = 0;  // restart after a successful install (0 = no)

// Called by the Arduino core at start-up: true means "do not mark this firmware good yet".
extern "C" bool verifyRollbackLater() { return true; }

void otaUpload() {
  HTTPUpload &up = web.upload();
  if (up.status == UPLOAD_FILE_START) {
    otaError = "";
    Serial.printf("OTA: receiving %s\n", up.filename.c_str());
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (!otaError.isEmpty()) return;
    if (up.totalSize == 0) {  // first chunk: the image header says which chip it is for
      if (up.currentSize < 16 || up.buf[0] != 0xE9) {
        otaError = "That is not a firmware image (use firmware.bin).";
      } else if ((up.buf[12] | (up.buf[13] << 8)) != CONFIG_IDF_FIRMWARE_CHIP_ID) {
        otaError = "That firmware is for a different chip.";
      } else if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) {
        otaError = String("Cannot start the update: ") + Update.errorString();
      }
    }
    if (otaError.isEmpty() && Update.write(up.buf, up.currentSize) != up.currentSize) {
      otaError = String("Write failed: ") + Update.errorString();
    }
  } else if (up.status == UPLOAD_FILE_END) {
    if (otaError.isEmpty() && !Update.end(true)) otaError = String("Image rejected: ") + Update.errorString();
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    Update.abort();
    otaError = "Upload interrupted.";
  }
}

void otaDone() {
  if (otaError.isEmpty()) {
    Serial.println("OTA: installed, restarting");
    web.send(200, "text/plain", "ok");
    otaRestartAt = millis() + 1000;
    if (otaRestartAt == 0) otaRestartAt = 1;
  } else {
    Serial.printf("OTA failed: %s\n", otaError.c_str());
    if (Update.isRunning()) Update.abort();
    web.send(400, "text/plain", otaError);
  }
}

// Marks the running firmware good once it has run long enough with everything up.
void otaHealthCheck() {
  static bool done = false;
  if (done || millis() < OTA_HEALTH_MS || (config.ios && !wifiOn)) return;
  done = true;
  esp_ota_img_states_t state;
  if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK &&
      state == ESP_OTA_IMG_PENDING_VERIFY) {
    esp_ota_mark_app_valid_cancel_rollback();
    Serial.println("OTA: new firmware ran 30 s, kept");
  }
}
#endif

#ifdef BATT_ADC_PIN
// Battery voltage through the divider module (BATT_DIVIDER), smoothed (slow low-pass) so the reading does not jump.
// batteryMv() is 0 until the first reading.
uint16_t batteryMv() {
  static float mv = 0;
  static uint32_t lastRead = 0;
  if (mv == 0 || millis() - lastRead >= 1000) {
    lastRead = millis();
    uint32_t sum = 0;
    for (int i = 0; i < 16; i++) sum += analogReadMilliVolts(BATT_ADC_PIN);
    float now = sum / 16.0f * BATT_DIVIDER;
    mv = (mv == 0) ? now : mv + (now - mv) * 0.2f;
  }
  return (uint16_t)lroundf(mv);
}

// Rough charge level of a Li-ion cell at rest: voltage to percent by straight lines between points.
uint8_t batteryPercent(uint16_t mv) {
  static const uint16_t v[] = {3300, 3500, 3600, 3700, 3800, 3900, 4000, 4100, 4200};
  static const uint8_t pc[] = {0, 5, 15, 30, 45, 60, 75, 90, 100};
  if (mv <= v[0]) return 0;
  for (int i = 1; i < 9; i++)
    if (mv <= v[i]) return pc[i - 1] + (pc[i] - pc[i - 1]) * (mv - v[i - 1]) / (v[i] - v[i - 1]);
  return 100;
}
#endif

void sendState() {
  char json[220];
  int n = snprintf(json, sizeof(json),
           "{\"ok\":%s,\"r\":%d,\"p\":%d,\"rz\":%u,\"pz\":%u,\"wb\":%u,\"db\":%u,\"m\":%u,\"ios\":%u",
           haveAngles ? "true" : "false", lastAngles[0], lastAngles[1], config.rollZone, config.pitchZone,
           config.wheelbase, config.drawbar, config.mount, config.ios);
#ifdef OTA_ENABLED
  n += snprintf(json + n, sizeof(json) - n, ",\"ota\":true,\"v\":\"%s\"", FIRMWARE_VERSION);
#endif
#ifdef BATT_ADC_PIN
  uint16_t bmv = batteryMv();
  n += snprintf(json + n, sizeof(json) - n, ",\"b\":%u,\"bp\":%u", bmv, batteryPercent(bmv));
#endif
  snprintf(json + n, sizeof(json) - n, "}");
  web.sendHeader("Cache-Control", "no-store");
  web.send(200, "application/json", json);
}

void sendImage(const uint8_t *data, size_t len) {
  web.sendHeader("Cache-Control", "max-age=86400");
  web.send_P(200, "image/png", (const char *)data, len);
}

// /api/config?rz=50&pz=50&wb=237&db=400&m=0 (zones in centidegrees, lengths in cm)
void handleConfig() {
  // Missing values keep the stored ones; anything out of range is refused by applyConfig().
  auto arg = [](const char *name, long current) {
    return web.hasArg(name) ? constrain(web.arg(name).toInt(), 0L, 65535L) : current;
  };
  Config n = config;
  n.rollZone = arg("rz", config.rollZone);
  n.pitchZone = arg("pz", config.pitchZone);
  n.wheelbase = arg("wb", config.wheelbase);
  n.drawbar = arg("db", config.drawbar);
  n.mount = arg("m", config.mount) > 255 ? 255 : arg("m", config.mount);
  if (applyConfig(n)) web.send(200, "text/plain", "ok");
  else web.send(400, "text/plain", "value out of range");
}

void setupWeb() {
  web.on("/", HTTP_GET, [] { web.send_P(200, "text/html", INDEX_HTML); });
  web.on("/van_back.png", HTTP_GET, [] { sendImage(van_back_png, sizeof(van_back_png)); });
  web.on("/van_side.png", HTTP_GET, [] { sendImage(van_side_png, sizeof(van_side_png)); });
  web.on("/api/state", HTTP_GET, sendState);
#ifdef OTA_ENABLED
  web.on("/api/ota", HTTP_POST, otaDone, otaUpload);
#endif
  web.on("/api/config", HTTP_POST, handleConfig);
  web.on("/api/zero", HTTP_POST, [] { zeroNow(); web.send(200, "text/plain", "ok"); });
  web.on("/api/clear", HTTP_POST, [] { clearZero(); web.send(200, "text/plain", "ok"); });
  web.on("/api/ios", HTTP_POST, [] {
    Config n = config;
    n.ios = web.arg("on") == "1";
    applyConfig(n);
    web.send(200, "text/plain", "ok");
  });
  web.onNotFound([] { web.send(404, "text/plain", "not found"); });
}

void startWifi() {
  WiFi.mode(WIFI_AP);
  WiFi.softAP(hotspotName().c_str(), hotspotPassword().c_str());
  MDNS.begin(MDNS_NAME);
  MDNS.addService("http", "tcp", 80);
  web.begin();
  wifiOn = true;
  Serial.printf("iOS mode on: Wi-Fi \"%s\", http://%s.local or http://%s\n", hotspotName().c_str(), MDNS_NAME,
                WiFi.softAPIP().toString().c_str());
}

void stopWifi() {
  web.stop();
  MDNS.end();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
  wifiOn = false;
  Serial.println("iOS mode off");
}

void toggleIosMode() {
  Config n = config;
  n.ios = !config.ios;
  applyConfig(n);
}

// BOOT button: double-tap toggles iOS mode, a 10 s hold is a factory reset.
void checkButton() {
  static bool down = false;
  static uint32_t changedAt = 0, downAt = 0, tapAt = 0;
  static int taps = 0;
  const uint32_t now = millis();
  const bool pressed = digitalRead(RESET_BTN_PIN) == LOW;
  if (pressed != down && now - changedAt >= DEBOUNCE_MS) {
    down = pressed;
    changedAt = now;
    if (down) {
      downAt = now;
    } else if (now - downAt < TAP_MAX_MS) {  // released: a short press is a tap
      if (taps == 1 && now - tapAt < DOUBLE_TAP_GAP_MS) {
        taps = 0;
        toggleIosMode();
      } else {
        taps = 1;
        tapAt = now;
      }
    } else {
      taps = 0;
    }
  }
  if (down && now - downAt >= RESET_HOLD_MS) factoryReset();
}

void setup() {
  Serial.begin(115200);
  Serial.printf("LevelGuage firmware for the %s\n", BOARD_NAME);
#ifdef OTA_ENABLED
  Serial.printf("Firmware version %s (updates over Wi-Fi in iOS mode)\n", FIRMWARE_VERSION);
#endif

  pinMode(RESET_BTN_PIN, INPUT_PULLUP);
#if LED_PIN >= 0
  pinMode(LED_PIN, OUTPUT);
#endif
  prefs.begin("levelguage", false);
  prefs.getBytes("config", &config, sizeof(config));  // keeps defaults if absent
  rollOffset = prefs.getFloat("rollOff", 0);
  pitchOffset = prefs.getFloat("pitchOff", 0);

#ifdef I2C_SDA
  Wire.begin(I2C_SDA, I2C_SCL);
#else
  Wire.begin();
#endif
  if (mpu.begin()) {
    mpuOk = true;
    mpu.setAccelerometerRange(MPU6050_RANGE_16_G);
    mpu.setFilterBandwidth(MPU6050_BAND_5_HZ);
  } else {
    // Keep running so the app can still connect; angles read as 0 and the
    // problem shows in the serial log.
    Serial.println("MPU6050 not found");
  }

  NimBLEDevice::init("LevelGuage");
  loadPin();  // after init: sets the passkey the phone must type
  Serial.printf("Pairing PIN: %06u\n", (unsigned)pin);
  // Bonding + man-in-the-middle protection + LE Secure Connections. The device only
  // "displays" a fixed passkey, so the phone asks the user to type it in.
  NimBLEDevice::setSecurityAuth(true, true, true);
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_DISPLAY_ONLY);
  server = NimBLEDevice::createServer();
  server->setCallbacks(new ServerCallbacks());
  NimBLEService *svc = server->createService(SERVICE_UUID);

  // *_AUTHEN: the link must be encrypted with an authenticated (passkey) bond, else the
  // phone is told "insufficient authentication" and Android starts pairing.
  anglesChar = svc->createCharacteristic(
      ANGLES_UUID, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::READ_AUTHEN | NIMBLE_PROPERTY::NOTIFY);
  configChar = svc->createCharacteristic(
      CONFIG_UUID, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::READ_AUTHEN | NIMBLE_PROPERTY::WRITE |
                       NIMBLE_PROPERTY::WRITE_AUTHEN);
  configChar->setCallbacks(new ConfigCallbacks());
  configChar->setValue((uint8_t *)&config, sizeof(config));
  NimBLECharacteristic *cmd = svc->createCharacteristic(
      COMMAND_UUID, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_AUTHEN);
  cmd->setCallbacks(new CommandCallbacks());

  NimBLECharacteristic *pinChar = svc->createCharacteristic(
      PIN_UUID, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_AUTHEN);
  pinChar->setCallbacks(new PinCallbacks());

  NimBLEAdvertising *adv = NimBLEDevice::getAdvertising();
  adv->addServiceUUID(SERVICE_UUID);
  adv->setName("LevelGuage");
  adv->start();
  Serial.printf("Advertising as LevelGuage, %d bond(s) stored\n", NimBLEDevice::getNumBonds());

  setupWeb();
  Serial.printf("iOS mode hotspot: \"%s\", password = PIN twice\n", hotspotName().c_str());
  if (config.ios) startWifi();
}

void loop() {
  checkButton();

#ifdef LED_HEARTBEAT
  // Power LED: a 40 ms flash every 5 s (about 1.9 mA x 0.8% = 15 uA average).
  {
    static uint32_t ledAt = 0;
    uint32_t t = millis() % 5000;
    if (t < 40 && !ledAt) { digitalWrite(LED_PIN, HIGH); ledAt = 1; }
    else if (t >= 40 && ledAt) { digitalWrite(LED_PIN, LOW); ledAt = 0; }
  }
#endif

  // iOS mode switched (app, web page or BOOT double-tap): start or stop the hotspot.
  if (wifiApplyAt != 0 && (int32_t)(millis() - wifiApplyAt) >= 0) {
    wifiApplyAt = 0;
    if (config.ios && !wifiOn) startWifi();
    else if (!config.ios && wifiOn) stopWifi();
  }
  if (wifiOn) web.handleClient();
#ifdef OTA_ENABLED
  otaHealthCheck();
#ifdef OTA_TEST_CRASH
  if (millis() > 10000) abort();  // test build only: proves a bad update rolls back
#endif
  if (otaRestartAt != 0 && (int32_t)(millis() - otaRestartAt) >= 0) {
    Serial.flush();
    ESP.restart();
  }
#endif

  // After a PIN change: forget every bond and restart, so every phone must pair again with the
  // new PIN. (Pairing after ble_store_clear() fails its DHKey check until the stack restarts.)
  if (unbondAt != 0 && (int32_t)(millis() - unbondAt) >= 0) {
    unbondAt = 0;
    Serial.printf("PIN changed to %06u, restarting\n", (unsigned)pin);
    clearBonds();
    Serial.flush();
    ESP.restart();
  }

  static uint32_t last = 0;
  if (millis() - last < SAMPLE_INTERVAL_MS) return;
  last = millis();

  float r = 0, p = 0;
  if (readRaw(r, p)) {
    int16_t out[2] = {(int16_t)lroundf((r - rollOffset) * 100.0f),
                      (int16_t)lroundf((p - pitchOffset) * 100.0f)};
    memcpy(lastAngles, out, sizeof(out));
    haveAngles = true;
#ifdef BATT_ADC_PIN
    // 7 bytes: roll, pitch, battery millivolts (uint16), battery percent (uint8)
    uint8_t rec[7];
    memcpy(rec, out, sizeof(out));
    uint16_t bmv = batteryMv();
    memcpy(rec + 4, &bmv, 2);
    rec[6] = batteryPercent(bmv);
    anglesChar->setValue(rec, sizeof(rec));
#else
    anglesChar->setValue((uint8_t *)out, sizeof(out));
#endif
    anglesChar->notify();  // no-op when nobody is subscribed
  }
}
