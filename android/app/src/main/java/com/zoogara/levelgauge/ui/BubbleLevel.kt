package com.zoogara.levelgauge.ui

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.zoogara.levelgauge.BUBBLE_FULL_SCALE_DEG
import com.zoogara.levelgauge.LevelStatus
import com.zoogara.levelgauge.bubbleOffset

private val Liquid = Color(0xFFDCE8A4)
private val Glass = Color(0xFF4A5A5E)
private val Mark = Color(0xFF3B4A4D)

/**
 * A spirit level: a round bullseye vial for roll and pitch together, a vertical tube for pitch
 * (the nose is up the screen) and a horizontal tube for roll, plus the numbers underneath.
 * The bubble floats to the high side, as on a real level.
 */
@Composable
fun BubbleLevel(
    roll: Double, pitch: Double,
    rollStatus: LevelStatus, pitchStatus: LevelStatus,
    rollAngle: String, pitchAngle: String,
    rollAdvice: String, pitchAdvice: String,
    landscape: Boolean,
    modifier: Modifier = Modifier,
) {
    val worst = if (rollStatus.ordinal >= pitchStatus.ordinal) rollStatus else pitchStatus
    val vials: @Composable (Modifier) -> Unit = { m ->
        Column(m, verticalArrangement = Arrangement.spacedBy(10.dp)) {
            Row(Modifier.weight(1f).fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                Bullseye(roll, pitch, statusColor(worst), Modifier.weight(1f).fillMaxHeight())
                Tube(pitch, vertical = true, statusColor(pitchStatus), Modifier.width(44.dp).fillMaxHeight())
            }
            Tube(roll, vertical = false, statusColor(rollStatus), Modifier.fillMaxWidth().height(44.dp))
        }
    }
    val readout: @Composable (Modifier) -> Unit = { m ->
        Column(m, verticalArrangement = Arrangement.Center, horizontalAlignment = Alignment.CenterHorizontally) {
            Reading("Roll (left / right)", rollAngle, rollAdvice, rollStatus, landscape)
            Spacer(Modifier.height(if (landscape) 6.dp else 12.dp))
            Reading("Pitch (nose / tail)", pitchAngle, pitchAdvice, pitchStatus, landscape)
        }
    }
    if (landscape) {
        Row(modifier, horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            vials(Modifier.weight(1f).fillMaxHeight())
            readout(Modifier.weight(1f).fillMaxHeight())
        }
    } else {
        Column(modifier, verticalArrangement = Arrangement.spacedBy(12.dp)) {
            vials(Modifier.weight(1f).fillMaxWidth())
            readout(Modifier.fillMaxWidth())
        }
    }
}

@Composable
private fun Reading(title: String, angle: String, advice: String, status: LevelStatus, compact: Boolean) {
    Column(horizontalAlignment = Alignment.CenterHorizontally) {
        Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Box(Modifier.size(14.dp).background(statusColor(status), CircleShape))
            Text(title, fontSize = if (compact) 14.sp else 16.sp)
        }
        Text(angle, fontSize = if (compact) 30.sp else 36.sp, fontWeight = FontWeight.Bold)
        Text(
            advice, fontSize = if (compact) 18.sp else 22.sp, textAlign = TextAlign.Center,
            color = MaterialTheme.colorScheme.onSurfaceVariant,
        )
    }
}

/** Round vial. Up the screen is the nose of the van, right is the right-hand side. */
@Composable
private fun Bullseye(roll: Double, pitch: Double, bubble: Color, modifier: Modifier) {
    Canvas(modifier) {
        val r = minOf(size.width, size.height) / 2f
        val c = Offset(size.width / 2f, size.height / 2f)
        val bubbleR = r * 0.14f
        val travel = r - bubbleR - r * 0.05f
        val (vx, vy) = bubbleOffset(roll, pitch, BUBBLE_FULL_SCALE_DEG)

        drawCircle(Liquid, r, c)
        drawCircle(Glass, r, c, style = Stroke(r * 0.04f))
        // Target rings and cross hair; the inner ring is where a level bubble sits.
        drawCircle(Mark, bubbleR, c, style = Stroke(r * 0.015f))
        drawCircle(Mark.copy(alpha = 0.5f), r * 0.5f, c, style = Stroke(r * 0.01f))
        drawLine(Mark.copy(alpha = 0.5f), Offset(c.x - r * 0.96f, c.y), Offset(c.x + r * 0.96f, c.y), r * 0.01f)
        drawLine(Mark.copy(alpha = 0.5f), Offset(c.x, c.y - r * 0.96f), Offset(c.x, c.y + r * 0.96f), r * 0.01f)

        val b = Offset(c.x + vx * travel, c.y - vy * travel)
        drawCircle(bubble.copy(alpha = 0.85f), bubbleR, b)
        drawCircle(Color.White.copy(alpha = 0.55f), bubbleR * 0.3f, Offset(b.x - bubbleR * 0.35f, b.y - bubbleR * 0.35f))
    }
}

/** Tube vial. A positive value moves the bubble right (horizontal) or up (vertical). */
@Composable
private fun Tube(value: Double, vertical: Boolean, bubble: Color, modifier: Modifier) {
    Canvas(modifier) {
        val len = if (vertical) size.height else size.width
        val thick = if (vertical) size.width else size.height
        val c = Offset(size.width / 2f, size.height / 2f)
        val bubbleLen = len * 0.16f
        val travel = (len - bubbleLen) / 2f - thick * 0.12f
        val pos = (value / BUBBLE_FULL_SCALE_DEG).coerceIn(-1.0, 1.0).toFloat() * travel

        drawRoundRect(Liquid, Offset.Zero, size, CornerRadius(thick / 2f))
        drawRoundRect(Glass, Offset.Zero, size, CornerRadius(thick / 2f), Stroke(thick * 0.07f))
        // The two marks the bubble sits between when level.
        mark(vertical, c, bubbleLen / 2f, thick)
        mark(vertical, c, -bubbleLen / 2f, thick)

        val bx = if (vertical) c.x else c.x + pos
        val by = if (vertical) c.y - pos else c.y
        val bs = if (vertical) Size(thick * 0.62f, bubbleLen) else Size(bubbleLen, thick * 0.62f)
        drawRoundRect(
            bubble.copy(alpha = 0.85f), Offset(bx - bs.width / 2f, by - bs.height / 2f), bs,
            CornerRadius(minOf(bs.width, bs.height) / 2f),
        )
    }
}

private fun DrawScope.mark(vertical: Boolean, c: Offset, along: Float, thick: Float) {
    val w = thick * 0.03f
    if (vertical) drawLine(Mark, Offset(c.x - thick * 0.38f, c.y - along), Offset(c.x + thick * 0.38f, c.y - along), w)
    else drawLine(Mark, Offset(c.x + along, c.y - thick * 0.38f), Offset(c.x + along, c.y + thick * 0.38f), w)
}
