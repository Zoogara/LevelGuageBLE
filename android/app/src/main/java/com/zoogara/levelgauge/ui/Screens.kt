package com.zoogara.levelgauge.ui

import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.ColorScheme
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.NavigationBar
import androidx.compose.material3.NavigationBarItem
import androidx.compose.material3.FilterChip
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Scaffold
import androidx.compose.material3.Slider
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.material3.darkColorScheme
import androidx.compose.material3.lightColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.foundation.isSystemInDarkTheme
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.rotate
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.ColorFilter
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.drawText
import androidx.compose.ui.text.rememberTextMeasurer
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import com.zoogara.levelgauge.Damping
import com.zoogara.levelgauge.GaugeApp
import com.zoogara.levelgauge.GaugeStyle
import com.zoogara.levelgauge.LevelStatus
import com.zoogara.levelgauge.R
import com.zoogara.levelgauge.Settings
import com.zoogara.levelgauge.ble.GaugeClient
import com.zoogara.levelgauge.ble.GaugeConfig
import com.zoogara.levelgauge.ble.GaugeState
import com.zoogara.levelgauge.ble.Link
import com.zoogara.levelgauge.ble.Mount
import com.zoogara.levelgauge.ble.Protocol
import com.zoogara.levelgauge.formatAngle
import com.zoogara.levelgauge.levelStatus
import com.zoogara.levelgauge.batteryText
import com.zoogara.levelgauge.linkText
import com.zoogara.levelgauge.pitchAdvice
import com.zoogara.levelgauge.rollAdvice
import com.zoogara.levelgauge.tiltDegrees
import kotlinx.coroutines.flow.StateFlow
import java.util.Locale
import kotlin.math.roundToInt

private val Green = Color(0xFF2E7D32)
private val Amber = Color(0xFFF9A825)
private val Red = Color(0xFFC62828)

internal fun statusColor(s: LevelStatus) = when (s) {
    LevelStatus.LEVEL -> Green
    LevelStatus.CLOSE -> Amber
    LevelStatus.OFF -> Red
}

@Composable
fun LevelGaugeApp(client: GaugeClient, gauge: StateFlow<GaugeState>, settings: Settings) {
    val scheme: ColorScheme = if (isSystemInDarkTheme()) darkColorScheme() else lightColorScheme()
    MaterialTheme(colorScheme = scheme) {
        var tab by rememberSaveable { mutableStateOf(0) }
        var permsOk by remember { mutableStateOf(client.hasPermissions()) }
        val launcher = rememberLauncherForActivityResult(ActivityResultContracts.RequestMultiplePermissions()) {
            permsOk = client.hasPermissions()
            if (permsOk) client.start(GaugeApp.OWNER)
        }
        LaunchedEffect(Unit) {
            if (!permsOk) launcher.launch(GaugeClient.requiredPermissions().toTypedArray())
        }

        BoxWithConstraints(Modifier.fillMaxSize()) {
        val landscape = maxWidth > maxHeight
        Scaffold(
            bottomBar = {
                if (landscape) {
                    // Slim tab strip: the gauge needs the height in landscape.
                    Row(
                        Modifier.fillMaxWidth().height(32.dp).background(MaterialTheme.colorScheme.surfaceContainer),
                    ) {
                        listOf("Gauge", "Setup").forEachIndexed { i, label ->
                            Box(
                                Modifier.weight(1f).fillMaxHeight().clickable { tab = i },
                                contentAlignment = Alignment.Center,
                            ) {
                                Text(
                                    label, fontSize = 14.sp,
                                    fontWeight = if (tab == i) FontWeight.Bold else FontWeight.Normal,
                                    color = if (tab == i) MaterialTheme.colorScheme.primary
                                    else MaterialTheme.colorScheme.onSurfaceVariant,
                                )
                            }
                        }
                    }
                } else {
                    NavigationBar {
                        NavigationBarItem(selected = tab == 0, onClick = { tab = 0 }, icon = {}, label = { Text("Gauge") })
                        NavigationBarItem(selected = tab == 1, onClick = { tab = 1 }, icon = {}, label = { Text("Setup") })
                    }
                }
            },
        ) { padding ->
            Box(Modifier.padding(padding).fillMaxSize()) {
                if (!permsOk) {
                    PermissionPrompt { launcher.launch(GaugeClient.requiredPermissions().toTypedArray()) }
                } else if (tab == 0) {
                    GaugeScreen(gauge, settings)
                } else {
                    SetupScreen(client, settings)
                }
            }
        }
        }
    }
}

@Composable
private fun PermissionPrompt(onGrant: () -> Unit) {
    Column(
        Modifier.fillMaxSize().padding(24.dp),
        verticalArrangement = Arrangement.Center,
        horizontalAlignment = Alignment.CenterHorizontally,
    ) {
        Text("Bluetooth permission is needed to talk to the level gauge.", textAlign = TextAlign.Center)
        Button(onClick = onGrant, modifier = Modifier.padding(top = 16.dp)) { Text("Grant permission") }
    }
}

@Composable
fun GaugeScreen(gauge: StateFlow<GaugeState>, settings: Settings) {
    val state by gauge.collectAsStateWithLifecycle()
    val flipRoll by settings.flipRoll.collectAsStateWithLifecycle()
    val flipPitch by settings.flipPitch.collectAsStateWithLifecycle()
    val tilt by settings.tilt.collectAsStateWithLifecycle()
    val style by settings.style.collectAsStateWithLifecycle()
    val cfg = state.config
    val angles = state.angles

    BoxWithConstraints(Modifier.fillMaxSize()) {
        // Wider than tall (landscape): cards side by side. Otherwise stacked.
        val landscape = maxWidth > maxHeight
        Column(
            Modifier.fillMaxSize().padding(if (landscape) 8.dp else 16.dp),
            verticalArrangement = Arrangement.spacedBy(if (landscape) 4.dp else 12.dp),
        ) {
            Text(
                linkText(state.link, state.message) +
                    if (angles != null && state.link == Link.CONNECTED) batteryText(angles.batteryMv, angles.batteryPercent) else "",
                style = if (landscape) MaterialTheme.typography.labelSmall else MaterialTheme.typography.labelLarge,
            )
            if (angles == null || cfg == null) {
                Box(Modifier.fillMaxSize(), contentAlignment = Alignment.Center) {
                    Text("Waiting for data…", style = MaterialTheme.typography.titleMedium)
                }
            } else {
                val roll = if (flipRoll) -angles.rollDeg else angles.rollDeg
                val pitch = if (flipPitch) -angles.pitchDeg else angles.pitchDeg
                if (style == GaugeStyle.BUBBLE) {
                    BubbleLevel(
                        roll, pitch,
                        levelStatus(roll, cfg.rollZoneCdeg / 100.0), levelStatus(pitch, cfg.pitchZoneCdeg / 100.0),
                        formatAngle(roll), formatAngle(pitch),
                        rollAdvice(angles.rollDeg, cfg.wheelbaseCm, flipRoll),
                        pitchAdvice(angles.pitchDeg, cfg.drawbarCm, flipPitch),
                        landscape, Modifier.weight(1f).fillMaxWidth(),
                    )
                } else {
                    val cards: @Composable (Modifier, Modifier) -> Unit = { rollMod, pitchMod ->
                        GaugeCard(
                            "Roll (left / right)", formatAngle(roll),
                            rollAdvice(angles.rollDeg, cfg.wheelbaseCm, flipRoll),
                            levelStatus(roll, cfg.rollZoneCdeg / 100.0), rollMod, landscape,
                            // Rear view. Positive roll = "raise left" = left side low = anticlockwise.
                            R.drawable.van_back, -tiltDegrees(roll, tilt), -roll, roll,
                        )
                        GaugeCard(
                            "Pitch (nose / tail)", formatAngle(pitch),
                            pitchAdvice(angles.pitchDeg, cfg.drawbarCm, flipPitch),
                            levelStatus(pitch, cfg.pitchZoneCdeg / 100.0), pitchMod, landscape,
                            // Side view, hitch on the left. Positive pitch = nose high = clockwise.
                            R.drawable.van_side, tiltDegrees(pitch, tilt), pitch, -pitch,
                        )
                    }
                    if (landscape) {
                        Row(
                            Modifier.weight(1f).fillMaxWidth(),
                            horizontalArrangement = Arrangement.spacedBy(12.dp),
                        ) { cards(Modifier.weight(1f).fillMaxHeight(), Modifier.weight(1f).fillMaxHeight()) }
                    } else {
                        cards(Modifier.weight(1f), Modifier.weight(1f))
                    }
                }
            }
        }
    }
}

@Composable
private fun GaugeCard(
    title: String, angle: String, advice: String, status: LevelStatus, modifier: Modifier, compact: Boolean,
    image: Int, tilt: Float, leftDeg: Double, rightDeg: Double,
) {
    // Dark text on amber, white on green and red, for contrast.
    val fg = if (status == LevelStatus.CLOSE) Color.Black else Color.White
    Column(
        modifier.fillMaxWidth().background(statusColor(status), RoundedCornerShape(16.dp)).padding(if (compact) 6.dp else 16.dp),
        verticalArrangement = Arrangement.Center,
        horizontalAlignment = Alignment.CenterHorizontally,
    ) {
        Text(title, color = fg, fontSize = if (compact) 14.sp else 18.sp)
        // Smaller picture inside two curved +-5 degree scales. Each marker line shows how high
        // that end of the van is (real angle, not the exaggerated picture tilt).
        val marker = if (status == LevelStatus.CLOSE) Color(0xFF0D47A1) else Color(0xFF00E5FF)
        Box(Modifier.weight(1f).fillMaxWidth(), contentAlignment = Alignment.Center) {
            Image(
                painterResource(image), contentDescription = null,
                colorFilter = ColorFilter.tint(fg),
                modifier = Modifier.fillMaxWidth(0.58f).fillMaxHeight(0.85f).rotate(tilt),
            )
            CurvedScales(leftDeg, rightDeg, fg, marker, Modifier.fillMaxSize())
        }
        Text(angle, color = fg, fontSize = if (compact) 30.sp else 40.sp, fontWeight = FontWeight.Bold)
        Text(advice, color = fg, fontSize = if (compact) 18.sp else 26.sp, textAlign = TextAlign.Center)
    }
}

/**
 * Two arcs centred on the picture, one each side: +5 at the top, 0 level with the centre, -5 at the
 * bottom. A contrasting radial line marks [leftDeg] on the left arc and [rightDeg] on the right.
 */
@Composable
private fun CurvedScales(leftDeg: Double, rightDeg: Double, color: Color, marker: Color, modifier: Modifier) {
    val measurer = rememberTextMeasurer()
    val label = TextStyle(color = color, fontSize = 10.sp)
    Canvas(modifier) {
        val cx = size.width / 2
        val cy = size.height / 2
        val r = size.width / 2 - 10.dp.toPx()
        val room = cy - 14.dp.toPx()
        // Up to +-30 degrees of arc, less if the card is short.
        val sweep = Math.toDegrees(Math.asin((room / r).toDouble().coerceIn(0.0, 0.5))).toFloat()
        fun pt(side: Float, deg: Float, radius: Float): Offset {
            val a = Math.toRadians((deg / 5f * sweep).toDouble())
            return Offset(cx + side * radius * Math.cos(a).toFloat(), cy - radius * Math.sin(a).toFloat())
        }
        for (side in floatArrayOf(-1f, 1f)) {
            drawArc(
                color, startAngle = if (side < 0) 180f - sweep else -sweep, sweepAngle = 2 * sweep, useCenter = false,
                topLeft = Offset(cx - r, cy - r), size = androidx.compose.ui.geometry.Size(2 * r, 2 * r),
                style = Stroke(width = 2.dp.toPx()),
            )
            for (d in -5..5) {
                val len = (if (d == 0) 9.dp else if (d % 5 == 0) 7.dp else 4.dp).toPx()
                drawLine(color, pt(side, d.toFloat(), r - len), pt(side, d.toFloat(), r + len), strokeWidth = 1.dp.toPx())
            }
            for ((d, text) in listOf(5f to "+5°", -5f to "−5°")) {
                val m = measurer.measure(text, label)
                val at = pt(side, d, r)
                drawText(m, topLeft = Offset(at.x - m.size.width / 2, if (d > 0) at.y - m.size.height - 7.dp.toPx() else at.y + 7.dp.toPx()))
            }
        }
        for ((side, deg) in listOf(-1f to leftDeg, 1f to rightDeg)) {
            val v = deg.coerceIn(-5.0, 5.0).toFloat()
            drawLine(marker, pt(side, v, r - 16.dp.toPx()), pt(side, v, r + 16.dp.toPx()), strokeWidth = 4.dp.toPx())
        }
    }
}

@Composable
fun SetupScreen(client: GaugeClient, settings: Settings) {
    val state by client.state.collectAsStateWithLifecycle()
    val flipRoll by settings.flipRoll.collectAsStateWithLifecycle()
    val flipPitch by settings.flipPitch.collectAsStateWithLifecycle()
    val damping by settings.damping.collectAsStateWithLifecycle()
    val tilt by settings.tilt.collectAsStateWithLifecycle()
    val style by settings.style.collectAsStateWithLifecycle()
    val cfg = state.config
    var confirmZero by remember { mutableStateOf(false) }
    // iOS mode can also be switched with the BOOT button, so fetch the current value.
    LaunchedEffect(Unit) { client.refreshConfig() }

    Column(
        Modifier.fillMaxSize().verticalScroll(rememberScrollState()).padding(16.dp),
        verticalArrangement = Arrangement.spacedBy(12.dp),
    ) {
        Text(linkText(state.link, state.message), style = MaterialTheme.typography.labelLarge)

        Text("Display (this phone)", style = MaterialTheme.typography.titleMedium)
        SwitchRow("Reverse roll direction", flipRoll, settings::setFlipRoll)
        SwitchRow("Reverse pitch direction", flipPitch, settings::setFlipPitch)
        Text("Damping (steadier numbers, slower response)")
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Damping.entries.forEach { d ->
                FilterChip(selected = damping == d, onClick = { settings.setDamping(d) }, label = { Text(d.label) })
            }
        }

        Text("Gauge style (this phone)")
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            GaugeStyle.entries.forEach { g ->
                FilterChip(selected = style == g, onClick = { settings.setStyle(g) }, label = { Text(g.label) })
            }
        }
        Text("Picture tilt: ${String.format(Locale.US, "%.1f", tilt)}x the real angle")
        Slider(
            value = tilt,
            onValueChange = { settings.setTilt((it * 2).roundToInt() / 2f) },
            valueRange = Settings.MIN_TILT..Settings.MAX_TILT,
            steps = 7,
        )

        Text("Calibration (stored on the device)", style = MaterialTheme.typography.titleMedium)
        if (cfg == null) {
            Text("Connect to the gauge to edit calibration.")
        } else {
            ConfigForm(cfg) { client.writeConfig(it) }
            SwitchRow("iOS mode (Wi-Fi hotspot and web page for iPhones)", cfg.iosMode) {
                client.writeConfig(cfg.copy(iosMode = it))
            }
            Text(
                "iOS mode uses much more battery. Double-tapping the BOOT button also turns it on or off.",
                style = MaterialTheme.typography.bodySmall,
            )
            PinSection(client, state.pinSupported)
            OutlinedButton(onClick = { confirmZero = true }, modifier = Modifier.fillMaxWidth()) {
                Text("Zero angles now")
            }
            TextButton(onClick = { client.clearZero() }, modifier = Modifier.fillMaxWidth()) {
                Text("Clear zero offsets")
            }
        }
    }

    if (confirmZero) {
        AlertDialog(
            onDismissRequest = { confirmZero = false },
            title = { Text("Zero angles?") },
            text = {
                Text(
                    "Make sure the gauge is firmly mounted on a known level surface. " +
                        "The current roll and pitch will become 0.",
                )
            },
            confirmButton = {
                TextButton(onClick = { client.zeroNow(); confirmZero = false }) { Text("Zero") }
            },
            dismissButton = { TextButton(onClick = { confirmZero = false }) { Text("Cancel") } },
        )
    }
}

@Composable
private fun PinSection(client: GaugeClient, supported: Boolean) {
    var pin by remember { mutableStateOf("") }
    var confirm by remember { mutableStateOf(false) }
    Text("Pairing PIN (stored on the device)", style = MaterialTheme.typography.titleMedium)
    if (!supported) {
        Text(
            "This gauge does not offer PIN changes. Update its firmware, or forget \"LevelGuage\" in the " +
                "phone's Bluetooth settings and pair again.",
            style = MaterialTheme.typography.bodySmall,
        )
        return
    }
    Field("New 6-digit PIN", pin, KeyboardOptions(keyboardType = KeyboardType.NumberPassword)) {
        pin = it.filter(Char::isDigit).take(6)
    }
    Button(
        onClick = { confirm = true },
        enabled = Protocol.isValidPin(pin),
        modifier = Modifier.fillMaxWidth(),
    ) { Text("Change PIN") }
    if (confirm) {
        AlertDialog(
            onDismissRequest = { confirm = false },
            title = { Text("Change the PIN?") },
            text = {
                Text(
                    "The gauge forgets every paired phone and disconnects. Each phone must pair again " +
                        "and type the new PIN ($pin). Holding the BOOT button for 10 seconds puts " +
                        "the factory PIN back.",
                )
            },
            confirmButton = {
                TextButton(onClick = { client.changePin(pin.toInt()); pin = ""; confirm = false }) { Text("Change") }
            },
            dismissButton = { TextButton(onClick = { confirm = false }) { Text("Cancel") } },
        )
    }
}

@Composable
private fun SwitchRow(label: String, checked: Boolean, onChange: (Boolean) -> Unit) {
    Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
        Text(label, Modifier.weight(1f))
        Switch(checked = checked, onCheckedChange = onChange)
    }
}

private fun fmtDeg(cdeg: Int) = String.format(Locale.US, "%.2f", cdeg / 100.0)

@Composable
private fun ConfigForm(cfg: GaugeConfig, onSave: (GaugeConfig) -> Unit) {
    // Re-seed the fields whenever the device reports a different config.
    var rollZone by remember(cfg) { mutableStateOf(fmtDeg(cfg.rollZoneCdeg)) }
    var pitchZone by remember(cfg) { mutableStateOf(fmtDeg(cfg.pitchZoneCdeg)) }
    var wheelbase by remember(cfg) { mutableStateOf(cfg.wheelbaseCm.toString()) }
    var drawbar by remember(cfg) { mutableStateOf(cfg.drawbarCm.toString()) }
    var mount by remember(cfg) { mutableStateOf(cfg.mount) }

    // Same limits the firmware enforces: zones up to 10 degrees, lengths up to 20 m.
    val parsed = run {
        val rz = rollZone.toDoubleOrNull()?.let { Math.round(it * 100).toInt() }
        val pz = pitchZone.toDoubleOrNull()?.let { Math.round(it * 100).toInt() }
        val wb = wheelbase.toIntOrNull()
        val db = drawbar.toIntOrNull()
        if (rz != null && pz != null && wb != null && db != null &&
            rz in 0..1000 && pz in 0..1000 && wb in 0..2000 && db in 0..2000
        ) GaugeConfig(rz, pz, wb, db, mount, cfg.iosMode) else null
    }

    val decimal = KeyboardOptions(keyboardType = KeyboardType.Decimal)
    val number = KeyboardOptions(keyboardType = KeyboardType.Number)
    Field("Roll level zone (± degrees)", rollZone, decimal) { rollZone = it }
    Field("Pitch level zone (± degrees)", pitchZone, decimal) { pitchZone = it }
    Field("Wheelbase / track width (cm)", wheelbase, number) { wheelbase = it }
    Field("Drawbar length (cm)", drawbar, number) { drawbar = it }
    Text("Mounting of the sensor unit")
    Column(verticalArrangement = Arrangement.spacedBy(4.dp)) {
        Mount.entries.forEach { m ->
            FilterChip(selected = mount == m.code, onClick = { mount = m.code }, label = { Text(m.label) })
        }
    }
    if (mount != cfg.mount) {
        Text(
            "Changing the mounting clears the zero offsets. Save, level the van, then use Zero angles " +
                "now, and check the reverse switches.",
            style = MaterialTheme.typography.bodySmall,
        )
    }
    Button(
        onClick = { parsed?.let(onSave) },
        enabled = parsed != null && parsed != cfg,
        modifier = Modifier.fillMaxWidth(),
    ) { Text(if (parsed == null) "Check values" else "Save to device") }
}

@Composable
private fun Field(label: String, value: String, keyboard: KeyboardOptions, onChange: (String) -> Unit) {
    OutlinedTextField(
        value = value,
        onValueChange = onChange,
        label = { Text(label) },
        singleLine = true,
        keyboardOptions = keyboard,
        modifier = Modifier.fillMaxWidth(),
    )
}
