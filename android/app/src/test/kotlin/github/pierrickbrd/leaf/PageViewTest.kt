package github.pierrickbrd.leaf

import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.test.junit4.v2.createComposeRule
import androidx.compose.ui.test.onRoot
import androidx.compose.ui.test.performTouchInput
import androidx.compose.ui.test.click
import androidx.test.core.app.ApplicationProvider
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Before
import org.junit.Rule
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

/** A page asks what a touch means at the moment of the touch, not as it was when the page was drawn (7 December 2026). */
@RunWith(RobolectricTestRunner::class)
@Config(qualifiers = "w480dp-h1600dp")
class PageViewTest {
    @get:Rule val compose = createComposeRule()
    private lateinit var server: LocalServer

    @Before fun start() {
        Strings.use(ApplicationProvider.getApplicationContext<android.content.Context>())
        PageImages.forget()
        server = LocalServer()
        server.answer = { server.sendPng(it) }
    }

    @After fun stop() = server.close()

    @Test fun a_touch_is_read_the_way_the_reader_is_set_now() {
        var way by mutableStateOf("left-to-right")
        val touches = mutableListOf<String>()
        compose.setContent {
            LeafTheme(dark = false) {
                val current = way
                PageView(Api(FixedWire(server.address)), "e1", PageInfo(0, 8, 12, false), 480, PageFit.Height, { _: Offset -> touches += current }, {})
            }
        }
        compose.waitForIdle()
        // The gesture is begun at the first touch and goes on: what it calls must be what the reader says at the second.
        compose.onRoot().performTouchInput { click(center) }
        compose.waitUntil(10_000) { touches.size == 1 }
        compose.runOnIdle { way = "right-to-left" }
        compose.waitForIdle()
        compose.onRoot().performTouchInput { click(center) }
        compose.waitUntil(10_000) { touches.size == 2 }
        assertEquals(listOf("left-to-right", "right-to-left"), touches)
    }
}
