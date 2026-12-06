package github.pierrickbrd.leaf

import com.google.zxing.BarcodeFormat
import com.google.zxing.qrcode.QRCodeWriter
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Test

class QrTest {
    private val scale = 6
    private val margin = 4

    /** A camera frame of [text] as a QR code: dark modules on white, `stride` bytes per row. */
    private fun frame(text: String, stride: Int): Triple<ByteArray, Int, Int> {
        val matrix = QRCodeWriter().encode(text, BarcodeFormat.QR_CODE, 0, 0)
        val width = (matrix.width + 2 * margin) * scale
        val height = (matrix.height + 2 * margin) * scale
        val pixels = ByteArray(stride * height) { 0xFF.toByte() }
        for (y in 0 until matrix.height) for (x in 0 until matrix.width) {
            if (!matrix.get(x, y)) continue
            for (dy in 0 until scale) for (dx in 0 until scale) {
                pixels[((y + margin) * scale + dy) * stride + (x + margin) * scale + dx] = 0
            }
        }
        return Triple(pixels, width, height)
    }

    @Test fun the_link_the_desktop_shows_is_read_back_and_is_a_link() {
        val link = "leaf://192.0.2.10:8081/lier/ABCDEFGH?empreinte=" + "0123456789abcdef".repeat(4)
        val (pixels, width, height) = frame(link, stride = 400)
        val text = QrAnalyzer {}.decode(pixels, 400, width, height)
        assertEquals(link, text)
        assertNotNull(Link.read(text!!))
    }

    @Test fun a_row_wider_than_the_image_is_read_the_same() {
        // Cameras pad their rows: the stride is not the width.
        val (pixels, width, height) = frame("leaf://127.0.0.1:8081/lier/HVCXGHF7", stride = 520)
        assertEquals("leaf://127.0.0.1:8081/lier/HVCXGHF7", QrAnalyzer {}.decode(pixels, 520, width, height))
    }

    @Test fun a_frame_with_no_code_in_it_says_nothing() {
        assertNull(QrAnalyzer {}.decode(ByteArray(300 * 300) { 0x80.toByte() }, 300, 300, 300))
    }

    @Test fun a_code_that_is_not_a_link_is_read_but_is_not_one() {
        val (pixels, width, height) = frame("https://example.org/", stride = 300)
        val text = QrAnalyzer {}.decode(pixels, 300, width, height)
        assertEquals("https://example.org/", text)
        assertNull(Link.read(text!!))
    }
}
