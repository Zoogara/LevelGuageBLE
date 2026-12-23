# LevelGuage over Bluetooth LE

A different take on the level gauge: instead of the ESP32 serving a Wi-Fi access point and a web page,
it sends the MPU6050 angles over Bluetooth LE to an Android app. The app does all the maths and
display and holds the calibration screens. Phone only: this version has no Android Auto support.

iPhones cannot install the app (no sideloading in Australia yet), so the device also has an **iOS mode**: it
runs its own Wi-Fi hotspot with a web page, similar to the original LevelGuage, while Bluetooth keeps working for Android phones. See
[iOS mode](#ios-mode-iphones).

```
MPU6050 --I2C--> ESP32 (BLE peripheral) --BLE--> Android app
                       \--Wi-Fi hotspot (iOS mode)--> Safari web page
```

| Folder | What |
|---|---|
| [`firmware/`](firmware) | PlatformIO project for the ESP32 (NimBLE, Adafruit MPU6050) |
| [`android/`](android) | Android app (Kotlin, Jetpack Compose) |
| [`PROTOCOL.md`](PROTOCOL.md) | The BLE service and characteristics both sides use |
| [`case/`](case) | 3D-printable case (STL files and the parametric CadQuery model) for the board, sensor and battery |

This is the version that includes Bluetooth support via an Android app. The earlier Wi-Fi access point and web page version is in the [LevelGuage](https://github.com/Zoogara/LevelGuage) repository, however this version also provides that functionality for IOS support.

## Hardware
Tested with a SparkFun ESP32 Thing (classic ESP32, 4 MB flash) and an MPU6050 breakout.

| ESP32 Thing | MPU6050 | |
|---|---|---|
| GPIO21 | SDA | I2C data |
| GPIO22 | SCL | I2C clock |
| 3V3 | VCC | |
| GND | GND | |

**Seeed Studio XIAO ESP32-C3** (second supported board, built with `pio run -e xiao_c3`; the Thing is the default environment):

| XIAO ESP32-C3 | MPU6050 | |
|---|---|---|
| D4 (GPIO6) | SDA | I2C data |
| D5 (GPIO7) | SCL | I2C clock |
| 3V3 | VCC | |
| GND | GND | |

The full wiring (battery holder, switch, charge + protection board, voltage sensor module (820 k + 180 k divider, ratio 5.56) on D1 / GPIO3, MPU6050) is in
[`hardware/xiao-c3-schematic.svg`](hardware/xiao-c3-schematic.svg).

**Two C3 hardware versions.** The first C3 build used a 100 k + 100 k battery divider (reads 2 x the pin voltage); its
schematic is archived as [`hardware/archive/xiao-c3-schematic-v1-100k-divider.svg`](hardware/archive/xiao-c3-schematic-v1-100k-divider.svg)
and its firmware is built with `pio run -e xiao_c3_v1` (published as `releases/archive/…-xiao-c3-v1-…bin`). Newer builds use the
voltage sensor module and the `xiao_c3` environment (ratio 5.56). Install the firmware that matches the board, because the
wrong one makes the battery reading wrong (nothing else changes).

On the XIAO the BOOT button is GPIO9 (the double-tap and 10-second hold work the same) and there is no on-board user LED. An external power LED on D2 / GPIO4 (2 mm red 600 mcd LED, 680 Ω to GND,
about 1.9 mA) flashes for 40 ms every 5 seconds, which averages about 15 µA; the factory reset makes it flicker. Serial output comes over the board's own USB port. The C3 build reads the battery voltage (shown in
the app's and web page's status line as volts and a rough percent, with a low-battery warning at 15%; the percent
is a guide only). The C3 build also supports [firmware updates over Wi-Fi](#updating-the-firmware-over-wi-fi-xiao-esp32-c3-only).

- Leave AD0 unconnected or tied to GND (I2C address 0x68). Tied high it moves to 0x69 and the firmware will not find it.
- INT is not used.
- If your breakout has no I2C pull-ups, add 4.7 kΩ from SDA and SCL to 3V3.
- Other boards: change `board` in `firmware/platformio.ini` and, if the default I2C pins differ, pass the pins to `Wire.begin()`.

## Firmware
Needs [PlatformIO](https://platformio.org/).

```
cd firmware
pio run -t upload        # ESP32 Thing; add --upload-port /dev/cu.usbserial-XXXX if there are several
pio run -e xiao_c3 -t upload   # XIAO ESP32-C3
```
Board-specific pins live in `firmware/src/board.h`; each board has its own PlatformIO environment.

**Pairing PIN.** Each device picks its own random 6-digit **factory PIN** the very first time it starts and
keeps it for good. It is printed on the serial console (115200 baud) at every start: `Pairing PIN: 123456`
(the PIN in use) and `Factory PIN: 123456`. Write the factory PIN down and store it in the case or in a safe spot. You can change the PIN from the
app (Setup, *Pairing PIN*). Holding the **BOOT** button (GPIO0, marked `0` on the SparkFun ESP32 Thing) for
10 seconds is a **factory reset**: the LED flickers, then the board erases the settings and pairings, puts the
PIN back to the factory PIN and restarts.

The board advertises as `LevelGuage`. Serial output (115200 baud) prints `Advertising as LevelGuage`, and
`MPU6050 not found` if the sensor does not answer, so check the wiring in that case. The first boot logs a few
`nvs_get_blob ... NOT_FOUND` lines. That is normal: nothing is saved yet, so defaults are used.

Calibration (level zones, wheelbase, drawbar) and the zero offsets are stored on the ESP32, so any phone sees the
same values.

The firmware uses the `huge_app` partition table (3 MB app, no over-the-air updates): Bluetooth, Wi-Fi and the
web page together do not fit the default 1.25 MB app partition. Settings, pairings and the factory PIN survive
the change.

## iOS mode (iPhones)
**Turning it on or off:** double-tap the BOOT button, or use the *iOS mode* switch in the Android app's Setup,
or (to turn it off) the button at the bottom of the web page's Setup. The setting is stored, so it survives a
power cycle. A factory reset turns it off.

**Battery:** iOS mode keeps the Wi-Fi radio on all the time, which uses several times more power than
Bluetooth alone. It does not turn itself off, so switch it off when no iPhone needs it.

**Connecting an iPhone:**
1. Join the Wi-Fi network `LevelGuage-XXXX` (the last four characters differ per device, and are printed on the
   serial console at start). The password is the pairing PIN typed twice: PIN `123456` gives `123456123456`.
   If the PIN is changed, the password changes with it.
2. Open Safari at **http://level.local** (or http://192.168.4.1) and bookmark it, or use *Add to Home Screen*.
   iOS may say the network has no internet; that is expected, and the phone uses mobile data for everything else.

The web page matches the app's card gauge: live roll and pitch, advice, the curved ±5° scales, and a Setup tab
with the reverse switches, damping and picture tilt (kept in the browser), the calibration and mounting
(stored on the device), *Zero angles now* and *Clear zero offsets*. The PIN can only be changed from the Android
app. Anyone who has the Wi-Fi password can change the calibration, just as anyone with the PIN can over Bluetooth.

## Updating the firmware over Wi-Fi (XIAO ESP32-C3 only)
The C3 build can replace its own firmware, so the USB port can stay sealed in the case. It works only while
**iOS mode** is on, because that is when the web page runs:

1. Get `firmware.bin` for the C3 (build it with `pio run -e xiao_c3`; it is `firmware/.pio/build/xiao_c3/firmware.bin`).
   Put it on the phone or laptop.
2. Turn iOS mode on (BOOT double-tap or the app's Setup switch), join the `LevelGuage-XXXX` Wi-Fi and open
   `http://level.local`.
3. Setup tab, *Firmware*: choose the file and *Install firmware*. Takes under 10 seconds; the gauge restarts.
   (From a laptop: `curl -F "firmware=@firmware.bin" http://192.168.4.1/api/ota`.)
4. Switch iOS mode off again to save the battery.

Safety: the flash has two app slots, and an upload goes into the idle one, so a failed or interrupted upload
changes nothing. A firmware for another chip, or a file that is not a firmware, is refused. A new firmware only
becomes permanent after it has run **30 seconds** with Bluetooth up (and the hotspot, if iOS mode is on); if it
crashes or resets before that, the bootloader goes back to the previous one. This does not catch firmware that
runs but misbehaves, and it cannot update the bootloader or partition table, which need USB. Anyone with the
hotspot password (the PIN twice) can install firmware. The page shows the installed version (the git commit; a
`-dirty` suffix means the build had uncommitted changes).

The ESP32 Thing build has no OTA: it uses one 3 MB app slot. Building with `-DOTA_TEST_CRASH` makes a firmware
that aborts 10 s after start, used to test the rollback. `FIRMWARE_VERSION_OVERRIDE=name pio run -e xiao_c3`
labels a test build.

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
Android shows a pairing dialog: type the device's PIN (see above). The phone remembers it afterwards. If you cancel or mistype, the app retries after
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
- *Gauge style* (this phone only): *Cards* (the default) or *Bubble level*, which draws a spirit level: a round bullseye vial for roll and pitch together, a vertical tube for pitch (nose up the screen) and a horizontal tube for roll. The bubble floats to the high side, as on a real level, and is coloured green, amber or red like the cards. Each vial runs to 5 degrees at its edge. The numbers and advice are shown underneath.
- *Picture tilt*: how much the gauge pictures exaggerate the real angle, 1x (true scale) to 5x in half steps. Default 1.5x. The numbers and advice are always the real values.
- *Calibration*: level zones, wheelbase / track width and drawbar length, saved to the device.
- *Mounting* (stored on the device): *Flat* is the default, case lying flat with the FRONT arrow forward. *Upright* mounts the case on its edge with the FRONT arrow pointing up, with the lid facing the front or rear of the van, or a side. Changing it clears the zero offsets, so level the van and use *Zero angles now* afterwards. Needs the firmware from this version.
- *Zero angles now*: makes the current attitude read 0. Do this with the unit mounted on a known level surface.
- *iOS mode* (stored on the device): turns the Wi-Fi hotspot and web page for iPhones on or off. See [iOS mode](#ios-mode-iphones).

## Images
`van_back.png` and `van_side.png` (in `android/app/src/main/res/drawable-nodpi`) are the line drawings from the earlier Wi-Fi version. They come from the web page of the earlier Wi-Fi version, and their original source and licence are not recorded.

## Release build (Google Play)
Play accepts only signed Android App Bundles. Signing uses an upload key that is **not** in this repository:

1. Create a keystore once, outside the repository (`keytool -genkeypair -keystore ~/.levelguage-keys/upload.jks -alias levelguage-upload -keyalg RSA -keysize 4096 -validity 10000`). Back it up somewhere safe. Play App Signing lets you reset a lost upload key, but only with Google's help.
2. Create `android/keystore.properties` (git-ignored) with `storeFile`, `storePassword`, `keyAlias` and `keyPassword`.
3. `cd android && ./gradlew bundleRelease` gives `app/build/outputs/bundle/release/app-release.aab`. Raise `versionCode` in `app/build.gradle.kts` for every upload.

Without `keystore.properties` the release build is simply unsigned.

## Status and limits
- Verified: firmware builds, flashes and runs; the app pairs, connects, shows live angles,
  rotates without dropping the link; PIN change and factory reset re-pair the phone.
- **Not verified:** the Play Store route, the mounting sign conventions on an actual van, and iOS mode on a real
  iPhone (the web page was only checked in desktop Chrome against a mock).
- iOS mode: the hotspot shares the ESP32's single radio with Bluetooth, so Android updates may be slightly less
  smooth while it is on.
- **Security is a shared PIN**, not a per-pairing one. Reads and writes need a bonded,
  encrypted link, which stops casual access (notification privacy has not been tested), but anyone who learns the PIN can pair. Anyone with physical access can factory reset the board with the BOOT button.
  Pairing, including "pairing lost", has only been exercised on one phone.
