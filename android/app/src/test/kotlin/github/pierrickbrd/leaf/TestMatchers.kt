package github.pierrickbrd.leaf

import androidx.compose.ui.semantics.SemanticsActions
import androidx.compose.ui.semantics.SemanticsProperties
import androidx.compose.ui.test.SemanticsMatcher

/** What an icon on its own is to a test: something that can be touched and says nothing in words. */
val clickWithoutWords = SemanticsMatcher("a click without words") {
    it.config.contains(SemanticsActions.OnClick) && !it.config.contains(SemanticsProperties.Text)
}
