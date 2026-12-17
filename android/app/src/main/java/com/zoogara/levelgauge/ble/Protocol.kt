package com.zoogara.levelgauge.ble

import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.UUID

/** Wire format of the LevelGuage firmware. See ble/PROTOCOL.md. */
object Protocol {
    val SERVICE: UUID = UUID.fromString("8049a5e9-c276-46f4-aa35-135125375f5f")
    val ANGLES: UUID = UUID.fromString("4fd818f1-7bc1-48b6-8ed8-e88b4ec88467")
    val CONFIG: UUID = UUID.fromString("ddd32991-d620-4b2a-a727-7bacbb48c976")
    val COMMAND: UUID = UUID.fromString("8b135ebc-3fb6-4319-9765-e1f87c5be80a")
    val PIN: UUID = UUID.fromString("88c63ed6-c8bc-4b63-97f6-0d7e5197cc1c")
    val CCCD: UUID = UUID.fromString("00002902-0000-1000-8000-00805f9b34fb")

    const val CMD_ZERO_NOW: Byte = 0x01
    const val CMD_CLEAR_ZERO: Byte = 0x02

    private const val ANGLES_SIZE = 4  // roll, pitch; C3 firmware adds battery mV (uint16) and percent (uint8)
    private const val CONFIG_SIZE = 10
    private const val CONFIG_V1_SIZE = 8  // firmware without the mount byte

    fun parseAngles(bytes: ByteArray): Angles? {
        if (bytes.size < ANGLES_SIZE) return null
        val b = ByteBuffer.wrap(bytes).order(ByteOrder.LITTLE_ENDIAN)
        val roll = b.short.toInt()
        val pitch = b.short.toInt()
        if (bytes.size < ANGLES_SIZE + 3) return Angles(roll, pitch)
        val mv = b.short.toInt() and 0xFFFF
        val pct = b.get().toInt() and 0xFF
        // 0 mV means no battery reading yet (or this board has no battery sensing)
        return if (mv == 0) Angles(roll, pitch) else Angles(roll, pitch, mv, pct.coerceAtMost(100))
    }

    fun parseConfig(bytes: ByteArray): GaugeConfig? {
        // Shorter records come from older firmware; longer ones from newer firmware, whose extra
        // bytes are ignored so this app keeps working.
        if (bytes.size < CONFIG_V1_SIZE) return null
        val b = ByteBuffer.wrap(bytes).order(ByteOrder.LITTLE_ENDIAN)
        return GaugeConfig(
            rollZoneCdeg = b.short.toInt() and 0xFFFF,
            pitchZoneCdeg = b.short.toInt() and 0xFFFF,
            wheelbaseCm = b.short.toInt() and 0xFFFF,
            drawbarCm = b.short.toInt() and 0xFFFF,
            mount = if (bytes.size >= 9) b.get().toInt() and 0xFF else 0,
            iosMode = bytes.size >= 10 && b.get().toInt() != 0,
        )
    }

    const val PIN_MIN = 100000
    const val PIN_MAX = 999999

    fun isValidPin(text: String) = text.length == 6 && text.toIntOrNull()?.let { it in PIN_MIN..PIN_MAX } == true

    /** The 6-digit PIN as a little-endian uint32. */
    fun encodePin(pin: Int): ByteArray =
        ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(pin).array()

    fun encodeConfig(c: GaugeConfig): ByteArray =
        ByteBuffer.allocate(CONFIG_SIZE).order(ByteOrder.LITTLE_ENDIAN)
            .putShort(c.rollZoneCdeg.toShort())
            .putShort(c.pitchZoneCdeg.toShort())
            .putShort(c.wheelbaseCm.toShort())
            .putShort(c.drawbarCm.toShort())
            .put(c.mount.toByte())
            .put(if (c.iosMode) 1 else 0)
            .array()
}

/** Angles as reported by the device, in centidegrees (0.01 degrees). */
data class Angles(
    val rollCdeg: Int,
    val pitchCdeg: Int,
    /** Battery millivolts, or 0 when the device has no battery sensing. */
    val batteryMv: Int = 0,
    val batteryPercent: Int = 0,
) {
    val rollDeg: Double get() = rollCdeg / 100.0
    val pitchDeg: Double get() = pitchCdeg / 100.0
}

/** Calibration stored on the device. Zones in centidegrees, lengths in cm. */
data class GaugeConfig(
    val rollZoneCdeg: Int,
    val pitchZoneCdeg: Int,
    val wheelbaseCm: Int,
    val drawbarCm: Int,
    /** How the unit is mounted: see [Mount]. */
    val mount: Int = 0,
    /** iOS mode: the device also runs a Wi-Fi hotspot with a web page, for iPhones. */
    val iosMode: Boolean = false,
)

/** Mounting of the sensor unit. [code] is the byte sent to the device. */
enum class Mount(val code: Int, val label: String) {
    FLAT(0, "Flat (FRONT arrow forward)"),
    UPRIGHT_END(1, "Upright, FRONT up, lid faces front/rear"),
    UPRIGHT_SIDE(2, "Upright, FRONT up, lid faces a side"),
}
