package github.pierrickbrd.leaf

import androidx.compose.ui.graphics.toPixelMap
import androidx.compose.ui.test.SemanticsNodeInteraction
import androidx.compose.ui.test.captureToImage
import androidx.compose.ui.test.junit4.ComposeTestRule
import androidx.compose.ui.test.onAllNodesWithContentDescription
import androidx.compose.ui.test.onAllNodesWithText

/** What the screen tests wait for, said once: slow only when what they wait for does not come. */
private const val PATIENCE_MS = 20_000L

fun ComposeTestRule.waitForText(text: String) =
    waitUntil(PATIENCE_MS) { onAllNodesWithText(text).fetchSemanticsNodes().isNotEmpty() }

fun ComposeTestRule.waitForGone(text: String) =
    waitUntil(PATIENCE_MS) { onAllNodesWithText(text).fetchSemanticsNodes().isEmpty() }

fun ComposeTestRule.waitForTabs() =
    waitUntil(PATIENCE_MS) { onAllNodesWithContentDescription(Words.TAB_SHELF).fetchSemanticsNodes().isNotEmpty() }

/** What a canvas painted is only run when it is looked at: the picture is taken, and has more than one colour in it. */
fun SemanticsNodeInteraction.assertPainted(): SemanticsNodeInteraction {
    val pixels = captureToImage().toPixelMap()
    val colours = HashSet<Int>()
    for (y in 0 until pixels.height step 3) for (x in 0 until pixels.width step 3) {
        colours += pixels[x, y].hashCode()
        if (colours.size > 1) return this
    }
    throw AssertionError("nothing was painted: the picture holds one colour")
}
