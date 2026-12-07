package github.pierrickbrd.leaf

import com.google.zxing.BarcodeFormat
import com.google.zxing.qrcode.QRCodeWriter

/** A camera frame of a QR code, as the tests of the scanner make it: dark modules on white, `stride` bytes to a row. */
class QrPicture(val pixels: ByteArray, val width: Int, val height: Int)

fun qrPicture(text: String, stride: Int? = null): QrPicture {
    val scale = 6
    val margin = 4
    val matrix = QRCodeWriter().encode(text, BarcodeFormat.QR_CODE, 0, 0)
    val width = (matrix.width + 2 * margin) * scale
    val height = (matrix.height + 2 * margin) * scale
    val row = stride ?: width
    val pixels = ByteArray(row * height) { 0xFF.toByte() }
    for (y in 0 until matrix.height) for (x in 0 until matrix.width) {
        if (!matrix.get(x, y)) continue
        for (dy in 0 until scale) for (dx in 0 until scale) pixels[((y + margin) * scale + dy) * row + (x + margin) * scale + dx] = 0
    }
    return QrPicture(pixels, width, height)
}
