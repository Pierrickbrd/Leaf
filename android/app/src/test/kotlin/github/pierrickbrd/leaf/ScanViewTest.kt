package github.pierrickbrd.leaf

import android.graphics.Rect
import android.media.Image
import androidx.camera.core.ImageInfo
import androidx.camera.core.ImageProxy
import androidx.compose.ui.test.junit4.v2.createComposeRule
import androidx.compose.ui.test.onNodeWithText
import androidx.compose.ui.test.performClick
import androidx.test.core.app.ApplicationProvider
import com.google.zxing.BarcodeFormat
import com.google.zxing.qrcode.QRCodeWriter
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Rule
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config
import java.nio.ByteBuffer

/** The page where a link is scanned: what the camera's frames are read as, and the ways out that do not need the camera. */
@RunWith(RobolectricTestRunner::class)
@Config(qualifiers = "w480dp-h1600dp")
class ScanViewTest {
    @get:Rule val compose = createComposeRule()

    @Before fun start() { Strings.use(ApplicationProvider.getApplicationContext<android.content.Context>()) }

    /** A frame as a camera hands it over: one plane of luminance, and whether it was closed after being read. */
    private class Frame(private val luminance: ByteArray, private val w: Int, private val h: Int, private val stride: Int) : ImageProxy {
        var closed = false
        private val plane = object : ImageProxy.PlaneProxy {
            override val rowStride get() = stride
            override val pixelStride get() = 1
            override val buffer: ByteBuffer get() = ByteBuffer.wrap(luminance)
            override fun <T : Any> unwrapAs(type: Class<T>): T? = null
        }
        override fun close() { closed = true }
        override val cropRect get() = Rect(0, 0, w, h)
        override fun setCropRect(rect: Rect?) {}
        override val format get() = 35
        override val height get() = h
        override val width get() = w
        override val timestamp get() = 0L
        override val imagePlanes get() = listOf<androidx.camera.common.ImagePlane>(plane)
        override fun getPlanes() = arrayOf(plane)
        override fun getImageInfo(): ImageInfo = throw UnsupportedOperationException()
        @androidx.camera.core.ExperimentalGetImage
        override fun getImage(): Image? = null
        override fun <T : Any> unwrapAs(type: Class<T>): T? = null
    }

    private fun qr(text: String): Frame {
        val matrix = QRCodeWriter().encode(text, BarcodeFormat.QR_CODE, 0, 0)
        val scale = 6; val margin = 4
        val w = (matrix.width + 2 * margin) * scale
        val h = (matrix.height + 2 * margin) * scale
        val pixels = ByteArray(w * h) { 0xFF.toByte() }
        for (y in 0 until matrix.height) for (x in 0 until matrix.width) if (matrix.get(x, y))
            for (dy in 0 until scale) for (dx in 0 until scale) pixels[((y + margin) * scale + dy) * w + (x + margin) * scale + dx] = 0
        return Frame(pixels, w, h, w)
    }

    @Test fun a_frame_with_a_code_says_its_text_and_is_always_given_back_to_the_camera() {
        var said: String? = null
        val frame = qr("leaf://127.0.0.1:8081/lier/HVCXGHF7")
        QrAnalyzer { said = it }.analyze(frame)
        assertEquals("leaf://127.0.0.1:8081/lier/HVCXGHF7", said)
        assertTrue(frame.closed)
    }

    @Test fun a_frame_without_a_code_says_nothing_and_is_still_given_back() {
        var said: String? = null
        val frame = Frame(ByteArray(200 * 200) { 0x80.toByte() }, 200, 200, 200)
        QrAnalyzer { said = it }.analyze(frame)
        assertNull(said)
        assertTrue(frame.closed)
    }

    @Test fun pasting_instead_and_going_back_are_ways_out_that_need_no_camera() {
        var pasted = 0; var back = 0
        compose.setContent { LeafTheme(dark = false) { ScanView(onLink = {}, onPaste = { pasted++ }, onBack = { back++ }) } }
        compose.onNodeWithText(Words.SCAN_TITLE).assertExists()
        compose.onNodeWithText(Words.SCAN_HINT).assertExists()
        compose.onNodeWithText(Words.PASTE_INSTEAD).performClick()
        assertEquals(1, pasted)
        compose.onAllNodes(clickWithoutWords)[0].performClick()
        assertEquals(1, back)
    }
}
