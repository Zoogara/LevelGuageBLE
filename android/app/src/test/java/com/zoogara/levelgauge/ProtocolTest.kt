package com.zoogara.levelgauge

import com.zoogara.levelgauge.ble.GaugeConfig
import com.zoogara.levelgauge.ble.Protocol
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test

class ProtocolTest {
    @Test fun configRoundTripKeepsMount() {
        val c = GaugeConfig(50, 75, 237, 400, mount = 2, iosMode = true)
        val bytes = Protocol.encodeConfig(c)
        assertEquals(10, bytes.size)
        assertEquals(c, Protocol.parseConfig(bytes))
    }

    @Test fun oldEightByteConfigMeansFlat() {
        val old = Protocol.encodeConfig(GaugeConfig(50, 50, 237, 400, mount = 1)).copyOf(8)
        assertEquals(0, Protocol.parseConfig(old)?.mount)
    }

    @Test fun nineByteConfigMeansIosOff() {
        val nine = Protocol.encodeConfig(GaugeConfig(50, 50, 237, 400, mount = 2, iosMode = true)).copyOf(9)
        assertEquals(GaugeConfig(50, 50, 237, 400, mount = 2, iosMode = false), Protocol.parseConfig(nine))
    }

    @Test fun shortRejectedLongerAccepted() {
        assertNull(Protocol.parseConfig(ByteArray(7)))
        assertEquals(GaugeConfig(0, 0, 0, 0), Protocol.parseConfig(ByteArray(12)))
    }

    @Test fun byteLayout() {
        val b = Protocol.encodeConfig(GaugeConfig(1, 2, 3, 4, mount = 1, iosMode = true))
        assertArrayEquals(byteArrayOf(1, 0, 2, 0, 3, 0, 4, 0, 1, 1), b)
    }

    @Test fun pinValidationAndEncoding() {
        assertEquals(true, Protocol.isValidPin("123456"))
        assertEquals(false, Protocol.isValidPin("012345"))
        assertEquals(false, Protocol.isValidPin("12345"))
        assertEquals(false, Protocol.isValidPin("1234567"))
        assertEquals(false, Protocol.isValidPin("12a456"))
        // 883733 = 0x000D7C15, little-endian
        assertArrayEquals(byteArrayOf(0x15, 0x7C, 0x0D, 0), Protocol.encodePin(883733))
    }
}
