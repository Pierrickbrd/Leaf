package github.pierrickbrd.leaf

import android.graphics.Bitmap
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.BoxScope
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.input.TextFieldState
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.Stable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalClipboard
import androidx.compose.ui.platform.ClipEntry
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.unit.dp
import com.google.zxing.BarcodeFormat
import com.google.zxing.common.BitMatrix
import com.google.zxing.qrcode.QRCodeWriter
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.NonCancellable
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

internal enum class DevicesFace { None, Rename, Link }

/** What the devices tab and its sheets share: the list, the name being typed, and the link being offered. */
@Stable
internal class DevicesUi {
    var face by mutableStateOf(DevicesFace.None)
    var shown by mutableStateOf(DevicesFace.Rename)
    var list by mutableStateOf<List<DeviceEntry>?>(null)
    var unreadable by mutableStateOf(false)
    var busy by mutableStateOf(false)
    var said by mutableStateOf<String?>(null)
    val name = TextFieldState()

    /** The code being offered, and what has become of it. */
    var issued by mutableStateOf<IssuedCode?>(null)
    var linkedName by mutableStateOf<String?>(null)
    var served by mutableStateOf(false)
    var seconds by mutableIntStateOf(0)
    var copied by mutableStateOf(false)
    /** Asked again for a new code: bumped, and the effect that offers one starts over. */
    var round by mutableIntStateOf(0)

    fun open(to: DevicesFace) { face = to; shown = to }

    fun close() {
        face = DevicesFace.None
        said = null
    }
}

@Composable
internal fun rememberDevicesUi() = remember { DevicesUi() }

/**
 * « Appareils » of the settings: this device, who it opens on, a link to relate another, and the
 * others — seen, not touched. Removing or moving a device is a computer's: the server refuses a phone
 * that, so a key taken out of one cannot cut the others off.
 */
@Composable
internal fun DevicesPart(api: Api, bond: Bond, seating: Seating, ui: DevicesUi, onWho: () -> Unit) {
    // Asked again when the server says the devices moved: one linked, renamed or removed from another.
    LaunchedEffect(Changes.devices) {
        val list = withContext(Dispatchers.IO) { Devices.list(api) }
        if (list != null) { ui.list = list; ui.unreadable = false } else if (ui.list == null) ui.unreadable = true
    }
    val others = ui.list?.filter { !it.here }.orEmpty()
    val here = ui.list?.firstOrNull { it.here }
    val profileName = { id: String -> seating.profiles.firstOrNull { it.id == id }?.name }
    Group(Words.DEVICES_THIS) {
        SettingRow(Words.DEVICES_NAME, R.drawable.ic_smartphone, bond.name, chevron = true, onClick = {
            ui.name.edit { replace(0, length, bond.name.orEmpty()) }
            ui.open(DevicesFace.Rename)
        })
        SettingRow(
            Words.DEVICES_AT_OPENING, R.drawable.ic_swap_horiz,
            if (here?.kept == true) profileName(here.profile) ?: Words.DEVICES_ASK_WHO else Words.DEVICES_ASK_WHO,
            onClick = onWho,
        )
    }
    Group {
        SettingRow(Words.DEVICES_LINK_ANOTHER, R.drawable.ic_add_link, null, onClick = { ui.open(DevicesFace.Link) })
    }
    Group(Words.DEVICES_OTHERS) {
        when {
            ui.unreadable -> SettingRow(Words.DEVICES_UNREADABLE, R.drawable.ic_error, null, chevron = false)
            ui.list == null -> SettingRow("…", R.drawable.ic_smartphone, null, chevron = false)
            others.isEmpty() -> SettingRow(Words.DEVICES_NONE_OTHER, R.drawable.ic_smartphone, null, chevron = false)
            else -> others.forEach { device ->
                SettingRow(
                    device.name, R.drawable.ic_smartphone, null, chevron = false,
                    note = listOfNotNull(
                        profileName(device.profile)?.let { Words.devicesOpensOn(it) }.takeIf { device.kept },
                        device.seenAt?.let { Words.devicesSeen(seenDate(it)) } ?: Words.devicesNeverSeen(),
                    ).joinToString(" · "),
                )
            }
        }
    }
    androidx.compose.material3.Text(
        Words.DEVICES_ONLY_ON_COMPUTER, style = Leaf.type.body12, color = Leaf.colors.inkFaint,
        modifier = Modifier.padding(horizontal = 24.dp),
    )
}

private fun seenDate(millis: Long): String =
    java.time.format.DateTimeFormatter.ofLocalizedDateTime(java.time.format.FormatStyle.MEDIUM, java.time.format.FormatStyle.SHORT)
        .withLocale(Strings.locale)
        .format(java.time.Instant.ofEpochMilli(millis).atZone(java.time.ZoneId.systemDefault()))

/** Asks for a code, shows it, and follows it until it is used, runs out or the sheet closes; then withdraws what is left of it. */
private suspend fun offerALink(api: Api, ui: DevicesUi) {
    ui.issued = null
    ui.said = null
    ui.served = false
    ui.linkedName = null
    ui.copied = false
    var id: String? = null
    try {
        when (val made = withContext(Dispatchers.IO) { Devices.issue(api) }) {
            is Issued.Made -> {
                id = made.code.id
                ui.issued = made.code
                if (!followTheCode(api, ui, made.code)) id = null
            }
            Issued.OnlyHere -> ui.said = Words.DEVICES_LINK_ONLY_HERE
            Issued.Refused -> ui.said = Words.DEVICES_LINK_REFUSED
            is Issued.Failed -> ui.said = Words.personalFailed((made.reply as? Reply.Answered)?.status, api.lastFailure)
        }
    } finally {
        val waiting = id
        if (waiting != null) withContext(NonCancellable + Dispatchers.IO) { Devices.withdraw(api, waiting) }
    }
}

/** Counts the code down and asks the server about it every two seconds; `false` once the server has taken it back or used it. */
private suspend fun followTheCode(api: Api, ui: DevicesUi, code: IssuedCode): Boolean {
    val deadline = System.currentTimeMillis() + minOf(code.expiresAt - System.currentTimeMillis(), 600_000L).coerceAtLeast(0)
    var turn = 0
    while (true) {
        ui.seconds = ((deadline - System.currentTimeMillis()) / 1000).toInt().coerceAtLeast(0)
        if (ui.seconds == 0) { ui.said = Words.DEVICES_LINK_EXPIRED; ui.issued = null; return true }
        if (turn++ % 2 == 0) {
            when (val followed = withContext(Dispatchers.IO) { Devices.follow(api, code.id) }) {
                is Followed.Served -> { ui.linkedName = followed.name; ui.served = true; return false }
                Followed.Gone -> { ui.said = Words.DEVICES_LINK_EXPIRED; ui.issued = null; return false }
                Followed.Waiting -> Unit
            }
        }
        delay(1000)
    }
}

/** The sheets of [DevicesPart]: the name of this device, and the link that relates another. */
@Composable
internal fun BoxScope.DevicesSheets(api: Api, bond: Bond, ui: DevicesUi) {
    val scope = rememberCoroutineScope()
    val clipboard = LocalClipboard.current
    val linking = ui.face == DevicesFace.Link

    // The code is asked for when the sheet opens and withdrawn when it closes, used or not: a code left
    // behind is a way in that nobody is looking at. Followed every two seconds while it is waiting.
    LaunchedEffect(linking, ui.round) { if (linking) offerALink(api, ui) }

    LeafSheet(ui.face != DevicesFace.None, onClose = { if (!ui.busy) ui.close() }) {
        when (ui.shown) {
            DevicesFace.Rename -> {
                Text(Words.DEVICES_RENAME_TITLE, style = Leaf.type.title20, color = Leaf.colors.ink)
                LeafField(Words.DEVICES_NAME, ui.name, "", KeyboardType.Text, help = Words.DEVICES_RENAME_HELP)
                ui.said?.let { FieldError(it) }
                LeafButton(Words.DEVICES_RENAME, enabled = !ui.busy && ui.name.text.isNotBlank()) {
                    ui.busy = true
                    ui.said = null
                    scope.launch {
                        val result = withContext(Dispatchers.IO) { Devices.rename(api, ui.name.text.toString()) }
                        ui.busy = false
                        when (result) {
                            is Renamed.Done -> { bond.rename(result.name); ui.close() }
                            is Renamed.Taken -> ui.said = Words.DEVICES_NAME_TAKEN
                            Renamed.Invalid -> ui.said = Words.DEVICES_NAME_INVALID
                            Renamed.Refused -> ui.said = Words.DEVICES_ONLY_THE_COMPUTER
                            is Renamed.Failed -> ui.said = Words.personalFailed((result.reply as? Reply.Answered)?.status, api.lastFailure)
                        }
                    }
                }
                LeafButton(Words.CANCEL, enabled = !ui.busy, filled = false) { ui.close() }
            }
            DevicesFace.Link -> {
                Text(Words.DEVICES_LINK_ANOTHER, style = Leaf.type.title20, color = Leaf.colors.ink)
                val code = ui.issued
                when {
                    ui.served -> {
                        Text(Words.devicesLinked(ui.linkedName), style = Leaf.type.body14, color = Leaf.colors.ink)
                        LeafButton(Words.DEVICES_LINK_ANOTHER_ONE, enabled = true, filled = false) { ui.round++ }
                    }
                    code != null -> {
                        InfoNote(Words.DEVICES_LINK_INTRO)
                        QrCode(code.link)
                        Text(code.link, style = Leaf.type.body12, color = Leaf.colors.inkSoft)
                        Text(Words.devicesLinkLeft(ui.seconds), style = Leaf.type.body12, color = Leaf.colors.inkSoft)
                        if (code.localNetwork) Text(Words.DEVICES_LINK_SAME_NETWORK, style = Leaf.type.body12, color = Leaf.colors.inkSoft)
                        LeafButton(if (ui.copied) Words.DEVICES_LINK_COPIED else Words.DEVICES_LINK_COPY, enabled = true, filled = false) {
                            scope.launch { clipboard.setClipEntry(ClipEntry(android.content.ClipData.newPlainText("", code.link))) }
                            ui.copied = true
                        }
                    }
                    ui.said != null -> {
                        FieldError(ui.said.orEmpty())
                        if (ui.said == Words.DEVICES_LINK_EXPIRED) LeafButton(Words.DEVICES_LINK_ANOTHER_ONE, enabled = true) { ui.round++ }
                    }
                    else -> Text(Words.DEVICES_LINK_PREPARING, style = Leaf.type.body14, color = Leaf.colors.inkSoft)
                }
                LeafButton(Words.CLOSE, enabled = true, filled = false) { ui.close() }
            }
            DevicesFace.None -> Unit
        }
    }
}

/** The link as a QR code: dark modules on white, with the quiet border a camera needs. */
@Composable
private fun QrCode(text: String) {
    val matrix: BitMatrix = remember(text) { QRCodeWriter().encode(text, BarcodeFormat.QR_CODE, 0, 0) }
    Canvas(Modifier.fillMaxWidth().aspectRatio(1f).background(Color.White, RoundedCornerShape(12.dp)).padding(14.dp)) {
        val cell = size.minDimension / matrix.width
        for (y in 0 until matrix.height) for (x in 0 until matrix.width) {
            if (matrix.get(x, y)) drawRect(Color.Black, Offset(x * cell, y * cell), Size(cell + 0.6f, cell + 0.6f))
        }
    }
}
