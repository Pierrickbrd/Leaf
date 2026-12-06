package github.pierrickbrd.leaf

import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.compositionLocalOf
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.withFrameNanos
import androidx.compose.ui.draw.alpha
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.unit.dp
import kotlinx.coroutines.delay

/** How long an answer may take before the page shows that it is waiting: a fast one is never covered. */
private const val PATIENCE_MS = 200L

/** The skeleton, once the wait is long enough to be seen as one; nothing before. */
@Composable
fun Waiting(content: @Composable () -> Unit) {
    var late by remember { mutableStateOf(false) }
    LaunchedEffect(Unit) { delay(PATIENCE_MS); late = true }
    if (late) content()
}

@Composable
private fun Block(modifier: Modifier, radius: Int = 8) {
    Box(modifier.clip(RoundedCornerShape(radius.dp)).background(Leaf.colors.onPaper))
}

/** The shelf's shape while it is asked for: three covers to a row, with their two lines. */
@Composable
fun ShelfSkeleton() {
    Column(Modifier.fillMaxSize().padding(horizontal = 16.dp, vertical = 12.dp), verticalArrangement = Arrangement.spacedBy(14.dp)) {
        repeat(4) {
            Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                repeat(3) {
                    Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                        Block(Modifier.fillMaxWidth().aspectRatio(2f / 3f), 10)
                        Block(Modifier.width(80.dp).height(12.dp), 6)
                        Block(Modifier.width(50.dp).height(10.dp), 5)
                    }
                }
            }
        }
    }
}

/** The home's shape while it is asked for: the reading, then two rows of covers under their titles. */
@Composable
fun HomeSkeleton() {
    Column(Modifier.fillMaxSize().verticalScroll(rememberScrollState()).padding(vertical = 16.dp), verticalArrangement = Arrangement.spacedBy(20.dp)) {
        Row(Modifier.padding(horizontal = 16.dp), horizontalArrangement = Arrangement.spacedBy(16.dp)) {
            Block(Modifier.width(132.dp).height(198.dp), 10)
            Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
                Block(Modifier.width(90.dp).height(12.dp), 6)
                Block(Modifier.width(170.dp).height(24.dp), 6)
                Block(Modifier.width(110.dp).height(14.dp), 6)
            }
        }
        repeat(2) {
            Column(verticalArrangement = Arrangement.spacedBy(12.dp)) {
                Block(Modifier.padding(start = 16.dp).width(120.dp).height(18.dp), 6)
                Row(Modifier.padding(horizontal = 16.dp), horizontalArrangement = Arrangement.spacedBy(12.dp)) {
                    repeat(3) {
                        Column(verticalArrangement = Arrangement.spacedBy(6.dp)) {
                            Block(Modifier.width(120.dp).height(180.dp), 10)
                            Block(Modifier.width(90.dp).height(12.dp), 6)
                        }
                    }
                }
            }
        }
    }
}

/** How many of the covers of a page are still on their way: what a page waits for before it shows. */
class CoverGate {
    var pending by mutableIntStateOf(0)
        private set

    fun begin() { pending++ }
    fun end() { pending-- }
}

val LocalCoverGate = compositionLocalOf<CoverGate?> { null }

/** The longest a page waits for its covers: past it, it shows what it has and the others come as they arrive. */
private const val COVERS_PATIENCE_MS = 2500L

/**
 * A page drawn out of sight until the covers it shows at first are in, with its [skeleton] where it will be.
 * It happens once, when the page comes: what is patched into it afterwards, and what scrolling brings
 * into view, arrives as it arrives. Covers already kept are not waited for, so a page the person comes
 * back to shows at once.
 */
@Composable
fun Gated(skeleton: @Composable () -> Unit, content: @Composable () -> Unit) {
    val gate = remember { CoverGate() }
    var shown by remember { mutableStateOf(false) }
    LaunchedEffect(Unit) {
        // Two frames: the covers are composed in the first and count themselves in the second.
        withFrameNanos { }
        withFrameNanos { }
        val limit = System.nanoTime() + COVERS_PATIENCE_MS * 1_000_000
        while (gate.pending > 0 && System.nanoTime() < limit) delay(30)
        shown = true
    }
    Box(Modifier.fillMaxSize()) {
        CompositionLocalProvider(LocalCoverGate provides gate) {
            Box(Modifier.fillMaxSize().alpha(if (shown) 1f else 0f)) { content() }
        }
        if (!shown) Waiting(skeleton)
    }
}
