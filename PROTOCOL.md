# LevelGuage BLE protocol (v1)

The ESP32 advertises as `LevelGuage` and exposes one GATT service. All
multi-byte values are **little-endian**. Angles are in **centidegrees**
(0.01°), so `-123` means -1.23°.

| Item | UUID | Properties | Payload |
|---|---|---|---|
| Service | `8049a5e9-c276-46f4-aa35-135125375f5f` | | |
| Angles | `4fd818f1-7bc1-48b6-8ed8-e88b4ec88467` | read, notify | `int16 roll, int16 pitch` (4 bytes) |
| Config | `ddd32991-d620-4b2a-a727-7bacbb48c976` | read, write | `uint16 rollZone, uint16 pitchZone, uint16 wheelbase, uint16 drawbar` (8 bytes) |
| Command | `8b135ebc-3fb6-4319-9765-e1f87c5be80a` | write | `uint8 opcode` (1 byte) |
| PIN | `88c63ed6-c8bc-4b63-97f6-0d7e5197cc1c` | write only | `uint32` new 6-digit PIN, 100000-999999 (4 bytes) |

## Angles
Already corrected by the stored zero offsets. Sent at 5 Hz while a client is
subscribed. The signs are whatever the MPU6050 axes give when mounted (same
maths as the old web firmware). Which direction means "raise left" depends on
how the board is mounted, so the app should have a sign flip setting, to be
confirmed on the van.

## Config
Stored in the ESP32's flash. Units: zones in centidegrees (50 = ±0.50°),
wheelbase and drawbar in centimetres. The phone app reads this on connect and
writes the whole record to change it. The record is 9 bytes: the four values above
plus `uint8 mount` (0 = flat, FRONT arrow forward; 1 = upright, FRONT arrow up, lid facing the
front or rear of the van; 2 = upright, FRONT arrow up, lid facing a side). Changing the mount also
clears the zero offsets. An 8-byte record (older app) is accepted and keeps the stored mount. A write
of any other length is ignored.

## Command opcodes
| Opcode | Meaning |
|---|---|
| `0x01` | Zero now: current roll/pitch become 0 (device must be level) |
| `0x02` | Clear zero offsets |

## Security
All four characteristics require an **encrypted, authenticated** link. The device uses LE Secure Connections
with bonding and MITM protection, and a fixed 6-digit **passkey** that the user types on the phone
(device I/O capability: display only). Without a bond, reads and writes fail with ATT error 5
(insufficient authentication) or 15 (insufficient encryption). The device disconnects any central whose
pairing does not end encrypted and authenticated.

The central should pair **before** discovering services (the Android app calls `createBond()` right after
connecting if the device is not bonded). Reads and writes are enforced by the device. Whether the stack
also refuses an unbonded central's notification subscription has not been tested, so do not rely on notifications
being private.

The passkey is a 6-digit PIN. Each device picks a random factory PIN on its very first start and keeps it in a
flash namespace that is never erased; both PINs are printed on the serial console at start. Writing the PIN
characteristic sets a new PIN; the device then deletes all bonds and restarts (about 0.5 s after acknowledging
the write), so each phone must pair again.
Holding the BOOT button (GPIO0) for 10 s erases all settings and bonds, restores the factory PIN and restarts the device.
A static PIN protects against casual or accidental access, not a determined attacker who can watch the
pairing: anyone who learns it can pair.
