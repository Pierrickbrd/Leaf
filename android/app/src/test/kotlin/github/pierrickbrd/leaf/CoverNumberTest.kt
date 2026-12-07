package github.pierrickbrd.leaf

import android.graphics.Bitmap
import android.graphics.Color
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.ui.Modifier
import androidx.compose.ui.test.assertIsDisplayed
import androidx.compose.ui.test.junit4.v2.createComposeRule
import androidx.compose.ui.test.onNodeWithText
import androidx.test.core.app.ApplicationProvider
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Rule
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

/** The number a borrowed cover wears: its word above it only when the edition holds both kinds, its ink by the picture's foot. */
@RunWith(RobolectricTestRunner::class)
@Config(qualifiers = "w200dp-h300dp")
class CoverNumberTest {
    @get:Rule val compose = createComposeRule()

    @Before fun start() { Strings.use(ApplicationProvider.getApplicationContext<android.content.Context>()) }

    private fun plain(colour: Int) = Bitmap.createBitmap(60, 90, Bitmap.Config.ARGB_8888).also { it.eraseColor(colour) }

    @Test fun a_pale_foot_wants_dark_ink_and_a_dark_one_white() {
        assertTrue(lightUnderVeil(plain(Color.WHITE)))
        assertFalse(lightUnderVeil(plain(Color.BLACK)))
    }

    @Test fun the_number_is_drawn_and_the_word_only_when_there_is_one() {
        compose.setContent {
            LeafTheme(dark = false) {
                Box(Modifier.fillMaxSize()) {
                    CoverNumber("12", "TOME", null)
                }
            }
        }
        compose.onNodeWithText("12").assertIsDisplayed()
        compose.onNodeWithText("TOME").assertIsDisplayed()
    }

    @Test fun without_a_word_only_the_number_stands() {
        compose.setContent { LeafTheme(dark = false) { Box(Modifier.fillMaxSize()) { CoverNumber("3", null, plain(Color.WHITE)) } } }
        compose.onNodeWithText("3").assertIsDisplayed()
        compose.onNodeWithText("TOME").assertDoesNotExist()
    }
}

