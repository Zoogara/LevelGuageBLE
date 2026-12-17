package com.zoogara.levelgauge

import com.zoogara.levelgauge.ble.GaugeConfig
import com.zoogara.levelgauge.ble.Protocol
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test

class LogicTest {
    @Test fun anglesDecodeLittleEndianSigned() {
        // roll = -123 (0xFF85), pitch = 250 (0x00FA)
        val a = Protocol.parseAngles(byteArrayOf(0x85.toByte(), 0xFF.toByte(), 0xFA.toByte(), 0x00))!!
        assertEquals(-123, a.rollCdeg)
        assertEquals(250, a.pitchCdeg)
        assertEquals(-1.23, a.rollDeg, 1e-9)
    }

    @Test fun anglesWithBatteryDecode() {
        // 3920 mV (0x0F50), 61 %
        val a = Protocol.parseAngles(byteArrayOf(0x85.toByte(), 0xFF.toByte(), 0xFA.toByte(), 0x00, 0x50, 0x0F, 61))!!
        assertEquals(250, a.pitchCdeg)
        assertEquals(3920, a.batteryMv)
        assertEquals(61, a.batteryPercent)
        assertEquals(0, Protocol.parseAngles(byteArrayOf(0, 0, 0, 0, 0, 0, 0))!!.batteryMv)
    }

    @Test fun batteryTextFormats() {
        assertEquals("", batteryText(0, 0))
        assertEquals(" · Battery 3.92 V (61%)", batteryText(3920, 61))
        assertEquals(" · Battery 3.50 V (5%), low: charge soon", batteryText(3500, 5))
    }

    @Test fun wrongLengthIsRejected() {
        assertNull(Protocol.parseAngles(ByteArray(3)))
        assertNull(Protocol.parseConfig(ByteArray(7)))
    }

    @Test fun configRoundTripsAndMatchesFirmwareLayout() {
        val c = GaugeConfig(rollZoneCdeg = 50, pitchZoneCdeg = 75, wheelbaseCm = 237, drawbarCm = 400)
        val bytes = Protocol.encodeConfig(c)
        assertEquals(10, bytes.size)
        // 50, 75, 237, 400 little-endian, then mount (0 = flat) and iOS mode (0 = off)
        assertEquals(listOf(50, 0, 75, 0, 237, 0, 400 and 0xFF, 400 shr 8, 0, 0), bytes.map { it.toInt() and 0xFF })
        assertEquals(c, Protocol.parseConfig(bytes))
    }

    @Test fun statusBands() {
        assertEquals(LevelStatus.LEVEL, levelStatus(-0.5, 0.5))
        assertEquals(LevelStatus.CLOSE, levelStatus(1.2, 0.5))
        assertEquals(LevelStatus.OFF, levelStatus(2.0, 0.5))
    }

    @Test fun rollAdviceDirectionAndFlip() {
        // 237 cm * sin(1.7 deg) ~= 7 cm
        assertEquals("Raise left 7 cm", rollAdvice(1.7, 237, flip = false))
        assertEquals("Raise right 7 cm", rollAdvice(-1.7, 237, flip = false))
        assertEquals("Raise right 7 cm", rollAdvice(1.7, 237, flip = true))
        assertEquals("Level", rollAdvice(0.01, 237, flip = false))
    }

    @Test fun pitchAdvice() {
        assertEquals("Lower jockey wheel 7 cm", pitchAdvice(1.0, 400, flip = false))
        assertEquals("Raise jockey wheel 7 cm", pitchAdvice(-1.0, 400, flip = false))
    }

    @Test fun angleFormatNeverShowsNegativeZero() {
        assertEquals("0.0°", formatAngle(-0.04))
        assertEquals("-1.2°", formatAngle(-1.23))
    }

    @Test fun tiltIsScaledAndCapped() {
        assertEquals(1.5f, tiltDegrees(1.0, 1.5f), 0.001f)
        assertEquals(-3.0f, tiltDegrees(-2.0, 1.5f), 0.001f)
        assertEquals(20f, tiltDegrees(30.0, 4f), 0.001f)
        assertEquals(-20f, tiltDegrees(-30.0, 4f), 0.001f)
    }

    @Test fun bubbleFloatsToTheHighSideAndStaysInsideTheVial() {
        val a = bubbleOffset(0.5, 0.0)
        assertEquals(0.1f, a.first, 0.001f); assertEquals(0f, a.second, 0.001f)   // left low: bubble right
        val b = bubbleOffset(0.0, -2.5)
        assertEquals(-0.5f, b.second, 0.001f)                                      // nose low: bubble down
        val c = bubbleOffset(6.0, 8.0)                                             // beyond the edge: clamped
        assertEquals(0.6f, c.first, 0.001f); assertEquals(0.8f, c.second, 0.001f)
    }
}
