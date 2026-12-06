package github.pierrickbrd.leaf

import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.text.input.TextFieldState
import androidx.compose.material3.Text
import androidx.compose.runtime.getValue
import androidx.compose.runtime.setValue
import androidx.compose.ui.test.assertIsDisplayed
import androidx.compose.ui.test.assertIsNotEnabled
import androidx.compose.ui.test.hasClickAction
import androidx.compose.ui.test.junit4.v2.createComposeRule
import androidx.compose.ui.test.onNodeWithText
import androidx.compose.ui.test.performClick
import androidx.compose.ui.text.input.KeyboardType
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner

/** The pieces every screen is made of: buttons, fields, switches, steppers and the bar. */
@RunWith(RobolectricTestRunner::class)
class PartsTest {
    @get:Rule val compose = createComposeRule()

    private fun show(dark: Boolean = false, content: @androidx.compose.runtime.Composable () -> Unit) =
        compose.setContent { LeafTheme(dark = dark) { content() } }

    @Test fun a_button_says_its_label_and_answers_a_touch_only_when_it_may() {
        var touched = 0
        show {
            Column {
                LeafButton("Go", enabled = true, onClick = { touched++ })
                LeafButton("Wait", enabled = false, filled = false, icon = R.drawable.ic_info, onClick = { touched += 10 })
            }
        }
        compose.onNodeWithText("Go").performClick()
        compose.onNodeWithText("Wait").performClick()
        assertEquals(1, touched)
    }

    @Test fun a_field_shows_its_label_its_placeholder_and_its_help_until_something_is_typed() {
        val state = TextFieldState()
        show {
            Column {
                LeafField("Name", state, "Type here", KeyboardType.Text, help = "Said under it")
                LeafField("", TextFieldState("x"), "", KeyboardType.Text, secret = true)
            }
        }
        compose.onNodeWithText("Name").assertIsDisplayed()
        compose.onNodeWithText("Type here").assertIsDisplayed()
        compose.onNodeWithText("Said under it").assertIsDisplayed()
        compose.runOnIdle { state.edit { append("abc") } }
        compose.onNodeWithText("Type here").assertDoesNotExist()
    }

    @Test fun the_switch_and_its_row_say_the_change_the_touch_asks_for() {
        val seen = mutableListOf<Boolean>()
        var on by androidx.compose.runtime.mutableStateOf(false)
        show { SwitchRow("Keep awake", on) { on = it; seen += it } }
        compose.onNodeWithText("Keep awake").assertIsDisplayed()
        compose.onNode(hasClickAction()).performClick()
        compose.waitForIdle()
        assertEquals(listOf(true), seen)
        assertTrue(on)
    }

    @Test fun a_segmented_choice_reports_the_one_touched_and_moves_its_mark() {
        var chosen by androidx.compose.runtime.mutableStateOf("a")
        show { Segmented(listOf("a" to "Alpha", "b" to "Beta", "z" to "Zed"), chosen) { chosen = it } }
        compose.onNodeWithText("Beta").performClick()
        compose.waitForIdle()
        assertEquals("b", chosen)
    }

    @Test fun a_stepper_stops_at_its_bounds() {
        var value by androidx.compose.runtime.mutableIntStateOf(1)
        show { Stepper(value, 0, 2, { "$it items" }) { value = it } }
        compose.onNodeWithText("1 items").assertIsDisplayed()
        val buttons = compose.onAllNodes(hasClickAction())
        buttons[1].performClick()
        compose.waitForIdle()
        assertEquals(2, value)
        compose.onAllNodes(hasClickAction())[1].assertIsNotEnabled()
        compose.onAllNodes(hasClickAction())[0].performClick()
        compose.onAllNodes(hasClickAction())[0].performClick()
        compose.waitForIdle()
        assertEquals(0, value)
    }

    @Test fun the_palette_refuses_a_colour_another_profile_has() {
        val names = listOf("ocre", "lagon", "rose")
        var chosen: String? = null
        show { ColorGrid(names, "ocre", mapOf("lagon" to "Camille")) { chosen = it } }
        compose.onNodeWithText("Camille").assertIsDisplayed()
        compose.onAllNodes(hasClickAction())[1].performClick()
        assertEquals(null, chosen)
        compose.onAllNodes(hasClickAction())[2].performClick()
        assertEquals("rose", chosen)
    }

    @Test fun the_small_texts_and_cards_are_drawn() {
        var back = 0
        var chosen = 0
        show(dark = true) {
            Column {
                LeafBar(onBack = { back++ }, title = "Settings")
                LeafBar()
                FormSection("group")
                FieldError("It failed")
                InfoNote("A note")
                ChoiceCard(R.drawable.ic_info, "Choice", "What it does") { chosen++ }
                Card { Text("inside") }
            }
        }
        compose.onNodeWithText("GROUP").assertIsDisplayed()
        compose.onNodeWithText("It failed").assertIsDisplayed()
        compose.onNodeWithText("A note").assertIsDisplayed()
        compose.onNodeWithText("inside").assertIsDisplayed()
        compose.onNodeWithText("Choice").performClick()
        compose.onAllNodes(hasClickAction())[0].performClick()
        assertEquals(1, chosen)
        assertEquals(1, back)
    }
}


