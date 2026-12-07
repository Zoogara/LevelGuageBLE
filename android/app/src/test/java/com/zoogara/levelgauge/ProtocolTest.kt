package com.zoogara.levelgauge

import com.zoogara.levelgauge.ble.GaugeConfig
import com.zoogara.levelgauge.ble.Protocol
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test

class ProtocolTest {
    @Test fun configRoundTripKeepsMount() {
        val c = GaugeConfig(50, 75, 237, 400, mount = 2)
        val bytes = Protocol.encodeConfig(c)
        assertEquals(9, bytes.size)
        assertEquals(c, Protocol.parseConfig(bytes))
    }

    @Test fun oldEightByteConfigMeansFlat() {
        val old = Protocol.encodeConfig(GaugeConfig(50, 50, 237, 400, mount = 1)).copyOf(8)
        assertEquals(0, Protocol.parseConfig(old)?.mount)
    }

    @Test fun wrongLengthRejected() {
        assertNull(Protocol.parseConfig(ByteArray(7)))
        assertNull(Protocol.parseConfig(ByteArray(10)))
    }

    @Test fun mountByteIsLast() {
        val b = Protocol.encodeConfig(GaugeConfig(1, 2, 3, 4, mount = 1))
        assertArrayEquals(byteArrayOf(1, 0, 2, 0, 3, 0, 4, 0, 1), b)
    }
}
