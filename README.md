# LevelGuage over Bluetooth LE

A different take on the level gauge: instead of the ESP32 serving a Wi-Fi access point and a web page,
it sends the MPU6050 angles over Bluetooth LE to an Android app. The app does all the maths and
display, holds the calibration screens, and also shows the gauge on Android Auto.

```
MPU6050 --I2C--> ESP32 (BLE peripheral) --BLE--> Android app --Android Auto--> car screen
```

| Folder | What |
|---|---|
| [`firmware/`](firmware) | PlatformIO project for the ESP32 (NimBLE, Adafruit MPU6050) |
| [`android/`](android) | Android app (Kotlin, Jetpack Compose, Car App Library) |
| [`PROTOCOL.md`](PROTOCOL.md) | The BLE service and characteristics both sides use |
| [`case/`](case) | 3D-printable case (STL files and the parametric CadQuery model) for the board, sensor and battery |

This is the Bluetooth version. The earlier Wi-Fi access point and web page version is in the [LevelGuage](https://github.com/Zoogara/LevelGuage) repository.

## Hardware
Tested with a SparkFun ESP32 Thing (classic ESP32, 4 MB flash) and an MPU6050 breakout.

| ESP32 Thing | MPU6050 | |
|---|---|---|
| GPIO21 | SDA | I2C data |
| GPIO22 | SCL | I2C clock |
| 3V3 | VCC | |
| GND | GND | |

- Leave AD0 unconnected or tied to GND (I2C address 0x68). Tied high it moves to 0x69 and the firmware will not find it.
- INT is not used.
- If your breakout has no I2C pull-ups, add 4.7 kΩ from SDA and SCL to 3V3.
- Other boards: change `board` in `firmware/platformio.ini` and, if the default I2C pins differ, pass the pins to `Wire.begin()`.

## Firmware
Needs [PlatformIO](https://platformio.org/).

```
cd firmware
pio run -t upload        # add --upload-port /dev/cu.usbserial-XXXX if there are several
```

**Pairing PIN.** Each device picks its own random 6-digit **factory PIN** the very first time it starts and
keeps it for good. It is printed on the serial console (115200 baud) at every start: `Pairing PIN: 123456`
(the PIN in use) and `Factory PIN: 123456`. Write the factory PIN on the case. You can change the PIN from the
app (Setup, *Pairing PIN*). Holding the **BOOT** button (GPIO0, marked `0` on the SparkFun ESP32 Thing) for
10 seconds is a **factory reset**: the LED flickers, then the board erases the settings and pairings, puts the
PIN back to the factory PIN and restarts.

The board advertises as `LevelGuage`. Serial output (115200 baud) prints `Advertising as LevelGuage`, and
`MPU6050 not found` if the sensor does not answer, so check the wiring in that case. The first boot logs a few
`nvs_get_blob ... NOT_FOUND` lines. That is normal: nothing is saved yet, so defaults are used.

Calibration (level zones, wheelbase, drawbar) and the zero offsets are stored on the ESP32, so any phone sees the
same values.

## Android app
**Prebuilt APK.** [`releases/`](releases) holds a zipped debug build (the file name ends with the commit it was built from). Unzip it, copy the `.apk` to the phone and open it, allowing installs from that source. It is debug-signed with the author's debug key, so a build made on another machine cannot install over it without uninstalling first. Not for Google Play.

Needs Android Studio (or a JDK 17+ and the Android SDK, platform 37). Package: `com.zoogara.levelgauge`.

```
cd android
./gradlew testDebugUnitTest assembleDebug
adb install -r app/build/outputs/apk/debug/app-debug.apk
```

If Gradle complains about the JDK, point `JAVA_HOME` at the one bundled with Android Studio.

On first run, allow the Bluetooth ("Nearby devices") permission. The app connects while it is in the foreground.

**Pairing (first time only).** The status line shows "Pairing: enter the 6-digit passkey when Android asks".
Android shows a pairing dialog: type the device's PIN (see above). The phone remembers it afterwards. Pair on
the phone, not in the car: Android Auto cannot show the dialog. If you cancel or mistype, the app retries after
about 15 seconds. Each additional phone pairs the same way with the same PIN.

**Changing the PIN.** In Setup (while connected), type a new 6-digit PIN and press *Change PIN*. The gauge forgets
every paired phone and disconnects; the app drops its side of the pairing too, reconnects and Android asks for
the new PIN. Other phones must pair again with the new PIN. After a factory reset the app notices the stale
pairing, forgets it and asks for the (new) PIN. If that does not happen, forget "LevelGuage" in the phone's
Bluetooth settings.

**Gauge tab:** roll and pitch cards, green inside your level zone, amber within 3x the zone, red beyond. Each card
shows the angle and how much to raise a side or the jockey wheel. Each card has a caravan picture (rear view for roll, side view for pitch) that tilts with the live angle, exaggerated so it is visible (1.5 times by default, set in Setup). Side by side in landscape. The advice is shown
even when green, so you can see the remaining difference.

**Setup tab:**
- *Reverse roll / pitch direction*: which way is "positive" depends on how the board is mounted. Flip these once
  after mounting it.
- *Damping* (Off / Low / Medium / High): smooths the readings and ignores jitter smaller than a small threshold
  so the numbers do not flicker. A change of more than 3 degrees always shows straight away.
- *Gauge style* (this phone only, Android Auto is unchanged): *Cards* (the default) or *Bubble level*, which draws a spirit level: a round bullseye vial for roll and pitch together, a vertical tube for pitch (nose up the screen) and a horizontal tube for roll. The bubble floats to the high side, as on a real level, and is coloured green, amber or red like the cards. Each vial runs to 5 degrees at its edge. The numbers and advice are shown underneath.
- *Picture tilt*: how much the gauge pictures exaggerate the real angle, 1x (true scale) to 5x in half steps. Default 1.5x. The numbers and advice are always the real values.
- *Calibration*: level zones, wheelbase / track width and drawbar length, saved to the device.
- *Mounting* (stored on the device): *Flat* is the default, case lying flat with the FRONT arrow forward. *Upright* mounts the case on its edge with the FRONT arrow pointing up, with the lid facing the front or rear of the van, or a side. Changing it clears the zero offsets, so level the van and use *Zero angles now* afterwards. Needs the firmware from this version.
- *Zero angles now*: makes the current attitude read 0. Do this with the unit mounted on a known level surface.

## Android Auto
The app registers as an Android Auto app in the **IoT** category (Car App Library 1.8.0-rc01, the first release
with that category) and shows roll and pitch as two large coloured tiles, each with a small van picture (rear view for roll, side view for pitch) above the angle, and the advice underneath. The pictures are static: Android Auto limits how often a screen may update. The car
screen holds the Bluetooth connection, so the phone app does not need to be open.

Testing with the Desktop Head Unit emulator (this is what has been tested):
1. Use a development phone. In Android Auto settings tap *Version* ten times, then
   *Developer settings > Start head unit server*.
2. `adb forward tcp:5277 tcp:5277`
3. Run the DHU (SDK Manager > *Android Auto Desktop Head Unit Emulator*), open **Level Gauge** in its launcher.

In a real car: Google documents that Car App Library apps ignore the "unknown sources" developer setting, so a
sideloaded APK will not show up. Distribute through Google Play, for personal use an internal test track in Play
Console is enough.

## Images
`van_back.png` and `van_side.png` (in `android/app/src/main/res/drawable-nodpi`) are the line drawings from the earlier Wi-Fi version. They come from the web page of the earlier Wi-Fi version, and their original source and licence are not recorded.

## Release build (Google Play)
Play accepts only signed Android App Bundles. Signing uses an upload key that is **not** in this repository:

1. Create a keystore once, outside the repository (`keytool -genkeypair -keystore ~/.levelguage-keys/upload.jks -alias levelguage-upload -keyalg RSA -keysize 4096 -validity 10000`). Back it up somewhere safe. Play App Signing lets you reset a lost upload key, but only with Google's help.
2. Create `android/keystore.properties` (git-ignored) with `storeFile`, `storePassword`, `keyAlias` and `keyPassword`.
3. `cd android && ./gradlew bundleRelease` gives `app/build/outputs/bundle/release/app-release.aab`. Raise `versionCode` in `app/build.gradle.kts` for every upload.

Without `keystore.properties` the release build is simply unsigned. Release builds only accept Google's Android Auto and Automotive OS hosts (`GaugeCarAppService`); debug builds accept any host.

## Status and limits
- Verified: firmware builds, flashes and runs; the app pairs, connects, shows live angles,
  rotates without dropping the link; the car screen works in the DHU, including with driving restrictions switched on, at 800x480 and 1280x720.
- **Not verified:** a real car, a 1920x1080 head unit, the Play Store route, and the mounting sign conventions on
  an actual van.
- **Security is a shared PIN**, not a per-pairing one. Reads and writes need a bonded,
  encrypted link, which stops casual access (notification privacy has not been tested), but anyone who learns the PIN can pair. Anyone with physical access can factory reset the board with the BOOT button.
  Pairing, including "pairing lost", has only been exercised on one phone.
- The car screen centres its two tiles with an invisible spacer. That is exact on a four-tile-wide grid and only
  approximate on other screen widths.
