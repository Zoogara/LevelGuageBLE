package com.zoogara.levelgauge

import kotlin.math.abs
import kotlin.math.hypot
import kotlin.math.roundToInt
import kotlin.math.sin

enum class LevelStatus { LEVEL, CLOSE, OFF }

/** Show amber when within this many multiples of the level zone. */
const val CLOSE_FACTOR = 3.0

fun levelStatus(angleDeg: Double, zoneDeg: Double): LevelStatus {
    val a = abs(angleDeg)
    return when {
        a <= zoneDeg -> LevelStatus.LEVEL
        a <= zoneDeg * CLOSE_FACTOR -> LevelStatus.CLOSE
        else -> LevelStatus.OFF
    }
}

/** Height to raise one side of the van, from roll angle and wheelbase (track). */
fun rollAdvice(rollDeg: Double, wheelbaseCm: Int, flip: Boolean): String {
    val angle = if (flip) -rollDeg else rollDeg
    val x = wheelbaseCm * sin(Math.toRadians(angle))
    val cm = abs(x).roundToInt()
    if (cm == 0) return "Level"
    // Same convention as the original web page: negative means raise right.
    return if (x < 0) "Raise right $cm cm" else "Raise left $cm cm"
}

/** Jockey wheel adjustment from pitch angle and drawbar length. */
fun pitchAdvice(pitchDeg: Double, drawbarCm: Int, flip: Boolean): String {
    val angle = if (flip) -pitchDeg else pitchDeg
    val x = drawbarCm * sin(Math.toRadians(angle))
    val cm = abs(x).roundToInt()
    if (cm == 0) return "Level"
    return if (x < 0) "Raise jockey wheel $cm cm" else "Lower jockey wheel $cm cm"
}

/** Angle text that never shows "-0.0". */
fun formatAngle(deg: Double): String {
    val r = (deg * 10).roundToInt() / 10.0
    return "%.1f°".format(if (r == 0.0) 0.0 else r)
}

/** Picture rotation for an angle: exaggerated by [factor] so small angles are visible, capped at 20 degrees. */
fun tiltDegrees(angleDeg: Double, factor: Float): Float =
    (angleDeg * factor).coerceIn(-20.0, 20.0).toFloat()

/** Angle at which the bubble reaches the edge of its vial. */
const val BUBBLE_FULL_SCALE_DEG = 5.0

/**
 * Where the bubble sits, as a vector inside the unit circle. A real bubble floats to the HIGH side:
 * roll > 0 means the left side is low, so the bubble goes right (x > 0); pitch > 0 means the nose
 * is high, so the bubble goes towards the nose (y > 0, "up" on screen).
 */
fun bubbleOffset(rollDeg: Double, pitchDeg: Double, fullScaleDeg: Double = BUBBLE_FULL_SCALE_DEG): Pair<Float, Float> {
    val x = rollDeg / fullScaleDeg
    val y = pitchDeg / fullScaleDeg
    val len = hypot(x, y)
    val k = if (len > 1.0) 1.0 / len else 1.0
    return Pair((x * k).toFloat(), (y * k).toFloat())
}
