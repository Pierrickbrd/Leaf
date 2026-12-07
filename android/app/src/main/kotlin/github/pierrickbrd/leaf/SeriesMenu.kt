package github.pierrickbrd.leaf

import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.compositionLocalOf
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import org.json.JSONObject

/** Opens the menu of a series from a cover held down, wherever it is drawn. */
val LocalMenuSeries = compositionLocalOf<(String) -> Unit> { {} }

/**
 * What a sheet says when the series it was opened for did not answer: it stayed empty, with nothing to say what was
 * wrong or to try again (7 December 2026).
 */
@Composable
internal fun ColumnScope.NotAnswered(onRetry: () -> Unit) {
    Text(Words.SERIES_UNREACHABLE, style = Leaf.type.title20, color = Leaf.colors.ink)
    MenuLine(R.drawable.ic_refresh, Words.RETRY, onRetry)
}

@Composable
internal fun MenuLine(icon: Int, label: String, onClick: () -> Unit) {
    Row(
        Modifier.fillMaxWidth().clickable(onClick = onClick).padding(vertical = 14.dp),
        verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(16.dp),
    ) {
        Glyph(icon, Leaf.colors.ink, 22.dp)
        Text(label, style = Leaf.type.body14, color = Leaf.colors.ink)
    }
}

/**
 * What can be done to a series without opening it: marked read or unread, its sense of reading chosen,
 * its information shown. It asks the series itself for its name and what it holds, so that a cover
 * on the home, which knows only a name, can open it as the series' own page does.
 */
@Composable
fun androidx.compose.foundation.layout.BoxScope.SeriesMenu(api: Api, id: String, open: Boolean, onClose: () -> Unit, onInfo: () -> Unit, shown: (Boolean) -> Unit = {}, onDirection: () -> Unit = {}) {
    val scope = rememberCoroutineScope()
    var info by remember(id) { mutableStateOf<Info?>(null) }
    var directing by remember { mutableStateOf(false) }
    var failed by remember(id) { mutableStateOf(false) }
    var round by remember(id) { mutableIntStateOf(0) }
    LaunchedEffect(id, open, round) {
        if (open) {
            info = withContext(Dispatchers.IO) { api.found("/series/$id")?.let { SeriesModel.parseInfo(it) } }
            failed = info == null
        } else directing = false
    }
    fun send(method: String, path: String, body: JSONObject?) {
        scope.launch {
            val reply = withContext(Dispatchers.IO) { api.call(method, path, body) }
            if (reply.landed) Changes.touched(id)
            onClose()
        }
    }
    LeafSheet(open, onClose = { if (directing) directing = false else onClose() }) {
        val i = info
        when {
            i != null && !directing -> {
                Text(i.name, style = Leaf.type.title20, color = Leaf.colors.ink)
                Text(Words.KIND_SERIES + " · " + Words.seriesCount(i.entries, i.read, i.noun), style = Leaf.type.body13, color = Leaf.colors.inkSoft)
                MenuLine(R.drawable.ic_done_all, Words.SERIES_MARK_READ) { shown(true); send("PATCH", "/series/$id/progress", JSONObject().put("finished", true)) }
                MenuLine(R.drawable.ic_close, Words.SERIES_MARK_UNREAD) { shown(false); send("DELETE", "/series/$id/progress", null) }
                // A webtoon has no sense of reading: it scrolls.
                if (!i.webtoon) MenuLine(R.drawable.ic_swap_horiz, Words.seriesDirection(Words.directionWord(i.chosenDirection ?: i.direction))) { directing = true }
                MenuLine(R.drawable.ic_menu_book, Words.MENU_INFO) { onClose(); onInfo() }
            }
            i != null -> {
                Text(Words.FACT_DIRECTION, style = Leaf.type.title20, color = Leaf.colors.ink)
                (listOf<String?>(null) + ReadingDirection.entries.map { it.server }).forEach { value ->
                    val chosen = i.chosenDirection == value
                    MenuLine(if (chosen) R.drawable.ic_check else R.drawable.ic_swap_horiz, Words.directionWord(value)) {
                        send("PUT", "/series/$id/reading-direction", JSONObject().put("readingDirection", value ?: JSONObject.NULL))
                        onDirection()
                    }
                }
            }
            failed -> NotAnswered { failed = false; round++ }
        }
    }
}
