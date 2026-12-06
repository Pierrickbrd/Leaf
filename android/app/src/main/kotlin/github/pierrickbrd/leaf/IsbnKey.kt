package github.pierrickbrd.leaf

import android.content.ClipData
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.ClipEntry
import androidx.compose.ui.platform.LocalClipboard
import androidx.compose.ui.unit.dp
import kotlinx.coroutines.launch

/** The key of the mockup: the green of the covers' accent in both themes, bars always dark on it. */
private val FACE = Color(0xFF2FB98B)
private val LIP = Color(0xFF1F8F6A)
private val INK = Color(0xFF0C100E)

/**
 * The ISBN of a volume as the barcode on the back of the book, on a key that copies the thirteen digits
 * when touched. An ISBN that is not one draws nothing here: the caller keeps its plain line.
 */
@Composable
fun IsbnKey(code: Ean.Code) {
    val clipboard = LocalClipboard.current
    val scope = rememberCoroutineScope()
    var copied by remember { mutableStateOf(false) }
    Box(Modifier.fillMaxWidth().background(LIP, RoundedCornerShape(12.dp)).padding(bottom = 6.dp)) {
        Row(
            Modifier.fillMaxWidth().background(FACE, RoundedCornerShape(12.dp))
                .clickable {
                    scope.launch { clipboard.setClipEntry(ClipEntry(ClipData.newPlainText("ISBN", code.digits))) }
                    copied = true
                }.padding(14.dp),
            horizontalArrangement = Arrangement.spacedBy(14.dp), verticalAlignment = Alignment.CenterVertically,
        ) {
            Box(Modifier.weight(1f).height(79.dp)) {
                Canvas(Modifier.fillMaxWidth().height(79.dp)) {
                    val module = size.width / 95f
                    code.bars.forEach { b ->
                        drawRoundRect(
                            INK, Offset(b.from * module, 0f), Size(b.width * module, if (b.guard) size.height else size.height - 9.dp.toPx()),
                            CornerRadius(module * 0.4f),
                        )
                    }
                }
            }
            Column(Modifier.width(112.dp), verticalArrangement = Arrangement.spacedBy(2.dp)) {
                Text(Words.INFO_ISBN, style = Leaf.type.body12, color = INK)
                code.lines.forEach { Text(it, style = Leaf.type.title20, color = INK) }
                Text(if (copied) Words.ISBN_COPIED else Words.ISBN_TOUCH, style = Leaf.type.body12, color = INK)
            }
        }
    }
}
