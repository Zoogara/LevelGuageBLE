// LevelGuage BLE firmware: MPU6050 angles over Bluetooth LE.
// Protocol: see ../PROTOCOL.md
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <NimBLEDevice.h>
#include <Preferences.h>
#include <Wire.h>

extern "C" int ble_store_clear(void);  // NimBLE: erase every stored bond

#define SERVICE_UUID "8049a5e9-c276-46f4-aa35-135125375f5f"
#define ANGLES_UUID  "4fd818f1-7bc1-48b6-8ed8-e88b4ec88467"
#define CONFIG_UUID  "ddd32991-d620-4b2a-a727-7bacbb48c976"
#define COMMAND_UUID "8b135ebc-3fb6-4319-9765-e1f87c5be80a"
#define PIN_UUID     "88c63ed6-c8bc-4b63-97f6-0d7e5197cc1c"

constexpr uint32_t SAMPLE_INTERVAL_MS = 200;  // 5 Hz
constexpr uint8_t CMD_ZERO_NOW = 0x01;
constexpr uint8_t CMD_CLEAR_ZERO = 0x02;
constexpr uint8_t RESET_BTN_PIN = 0;               // the board's BOOT / "0" button (GPIO0, active low)
constexpr uint8_t LED_PIN = 5;                // blue LED on the SparkFun ESP32 Thing
constexpr uint32_t RESET_HOLD_MS = 10000;     // hold BOOT this long for a factory reset

// Wire format of the config characteristic (little-endian, ESP32 is LE).
struct __attribute__((packed)) Config {
  uint16_t rollZone;    // centidegrees
  uint16_t pitchZone;   // centidegrees
  uint16_t wheelbase;   // cm
  uint16_t drawbar;     // cm
  uint8_t mount;        // 0 flat, 1 upright (lid to front/rear), 2 upright (lid to side)
};
constexpr size_t CONFIG_V1_SIZE = 8;  // older apps write 8 bytes (no mount)

Adafruit_MPU6050 mpu;
Preferences prefs;
Config config = {50, 50, 237, 400, 0};
float rollOffset = 0, pitchOffset = 0;  // degrees
bool mpuOk = false;
uint32_t pin = 0;                  // 6-digit pairing PIN, unique per device
uint32_t unbondAt = 0;             // when to drop bonds/clients after a PIN change (0 = never)
NimBLEServer *server = nullptr;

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
    digitalWrite(LED_PIN, i % 2);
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

class ConfigCallbacks : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic *c, NimBLEConnInfo &) override {
    NimBLEAttValue v = c->getValue();
    if (v.size() != sizeof(Config) && v.size() != CONFIG_V1_SIZE) return;  // ignore malformed writes
    Config n = config;  // an 8-byte write keeps the stored mount
    memcpy(&n, v.data(), v.size());
    // Sanity limits: zones up to 10 deg, lengths up to 20 m.
    if (n.rollZone > 1000 || n.pitchZone > 1000 || n.wheelbase > 2000 || n.drawbar > 2000 || n.mount > 2) {
      c->setValue((uint8_t *)&config, sizeof(config));  // revert to stored value
      return;
    }
    const bool mountChanged = n.mount != config.mount;
    config = n;
    saveConfig();
    if (mountChanged) {  // old zero offsets no longer mean anything
      rollOffset = pitchOffset = 0;
      saveOffsets();
    }
  }
};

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
    float r, p;
    switch (v.data()[0]) {
      case CMD_ZERO_NOW:
        if (readRaw(r, p)) {
          rollOffset = r;
          pitchOffset = p;
          saveOffsets();
        }
        break;
      case CMD_CLEAR_ZERO:
        rollOffset = pitchOffset = 0;
        saveOffsets();
        break;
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

void setup() {
  Serial.begin(115200);

  pinMode(RESET_BTN_PIN, INPUT_PULLUP);
  pinMode(LED_PIN, OUTPUT);
  prefs.begin("levelguage", false);
  prefs.getBytes("config", &config, sizeof(config));  // keeps defaults if absent
  rollOffset = prefs.getFloat("rollOff", 0);
  pitchOffset = prefs.getFloat("pitchOff", 0);

  Wire.begin();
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
}

void loop() {
  // BOOT button held for 10 s: factory reset.
  static uint32_t pressedAt = 0;
  if (digitalRead(RESET_BTN_PIN) == LOW) {
    if (pressedAt == 0) pressedAt = millis();
    if (millis() - pressedAt >= RESET_HOLD_MS) factoryReset();
  } else {
    pressedAt = 0;
  }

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
    anglesChar->setValue((uint8_t *)out, sizeof(out));
    anglesChar->notify();  // no-op when nobody is subscribed
  }
}
