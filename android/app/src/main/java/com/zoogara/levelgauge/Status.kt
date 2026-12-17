package com.zoogara.levelgauge

import com.zoogara.levelgauge.ble.Link

/** One-line connection status shown by the phone UI. */
fun linkText(link: Link, message: String?): String = message ?: when (link) {
    Link.IDLE -> "Not connected"
    Link.SCANNING -> "Looking for LevelGuage…"
    Link.CONNECTING -> "Connecting…"
    Link.PAIRING -> "Pairing: enter the 6-digit passkey when Android asks"
    Link.CONNECTED -> "Connected"
}

/** " · Battery 3.92 V (61%)" for the status line, or "" when the device has no battery sensing. */
fun batteryText(mv: Int, percent: Int): String {
    if (mv == 0) return ""
    val low = if (percent <= 15) ", low: charge soon" else ""
    return String.format(java.util.Locale.US, " · Battery %.2f V (%d%%)%s", mv / 1000.0, percent, low)
}
