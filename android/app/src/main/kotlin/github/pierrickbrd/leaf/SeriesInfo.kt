package github.pierrickbrd.leaf

import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxScope
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.Column
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp

/**
 * The card of a series from where its page is not open (a cover held down on the home): laid out as the
 * volume's card is — cover beside the facts — with the summary and the genres under, which a volume
 * has no use for.
 */
@OptIn(ExperimentalLayoutApi::class)
@Composable
fun BoxScope.SeriesInfo(api: Api, id: String, open: Boolean, onClose: () -> Unit) {
    var detail by remember(id) { mutableStateOf<Detail?>(null) }
    var failed by remember(id) { mutableStateOf(false) }
    var round by remember(id) { mutableIntStateOf(0) }
    LaunchedEffect(id, open, round) {
        if (open) {
            detail = SeriesModel.load(api, id)
            failed = detail == null
        }
    }
    LeafSheet(open, onClose = onClose) {
        val d = detail
        if (d != null) {
            val i = d.info
            Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
                Text(i.name, style = Leaf.type.title20, color = Leaf.colors.ink, modifier = Modifier.weight(1f))
                Box(Modifier.size(44.dp).clickable(onClick = onClose), contentAlignment = Alignment.Center) { Glyph(R.drawable.ic_close, Leaf.colors.inkSoft, 22.dp) }
            }
            val facts = listOfNotNull(
                i.medium?.let { Words.INFO_TYPE to ShelfModel.mediumWord(it) },
                i.status?.let { Words.INFO_STATUS to ShelfModel.statusWord(it) },
                i.authors.takeIf { it.isNotEmpty() }?.let { Words.INFO_AUTHORS to it.joinToString(", ") },
                i.artists.takeIf { it.isNotEmpty() }?.let { Words.INFO_ARTISTS to it.joinToString(", ") },
                i.universe?.let { Words.INFO_UNIVERSE to it },
                Words.INFO_CONTENT to i.noun.counted(i.entries),
            ) + factsOf(d)
            Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(16.dp)) {
                Cover(api, Covers.ofSeries(i.id), i.name, Modifier.size(112.dp, 168.dp))
                Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    facts.forEach { (name, value) ->
                        Row(horizontalArrangement = Arrangement.spacedBy(12.dp)) {
                            Text(name, style = Leaf.type.body12, color = Leaf.colors.inkFaint, modifier = Modifier.width(78.dp))
                            Text(value, style = Leaf.type.body13, color = Leaf.colors.ink, modifier = Modifier.weight(1f))
                        }
                    }
                }
            }
            i.summary?.let { Text(it, style = Leaf.type.body13, color = Leaf.colors.inkSoft) }
            if (i.genres.isNotEmpty()) FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) { i.genres.forEach { Tag(it) } }
        } else if (failed) NotAnswered { failed = false; round++ }
    }
}
