package github.pierrickbrd.leaf

import android.Manifest
import android.content.pm.PackageManager
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.camera.core.CameraSelector
import androidx.camera.core.ImageAnalysis
import androidx.camera.core.ImageProxy
import androidx.camera.core.Preview
import androidx.camera.lifecycle.ProcessCameraProvider
import androidx.camera.view.PreviewView
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.statusBarsPadding
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.foundation.background
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.StrokeJoin
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.lifecycle.compose.LocalLifecycleOwner
import androidx.compose.ui.unit.dp
import androidx.compose.ui.viewinterop.AndroidView
import androidx.core.content.ContextCompat
import com.google.zxing.BarcodeFormat
import com.google.zxing.BinaryBitmap
import com.google.zxing.DecodeHintType
import com.google.zxing.MultiFormatReader
import com.google.zxing.NotFoundException
import com.google.zxing.PlanarYUVLuminanceSource
import com.google.zxing.common.HybridBinarizer
import java.util.concurrent.Executors

/**
 * Reads a QR code out of camera frames, with ZXing and nothing from Google Play. The luminance
 * plane of a YUV frame is all a QR code needs.
 */
class QrAnalyzer(private val found: (String) -> Unit) : ImageAnalysis.Analyzer {
    private val reader = MultiFormatReader().apply {
        setHints(mapOf(DecodeHintType.POSSIBLE_FORMATS to listOf(BarcodeFormat.QR_CODE)))
    }

    override fun analyze(image: ImageProxy) {
        try {
            val plane = image.planes[0]
            val buffer = plane.buffer
            val data = ByteArray(buffer.remaining()).also { buffer.get(it) }
            decode(data, plane.rowStride, image.width, image.height)?.let(found)
        } finally {
            image.close()
        }
    }

    /** The text of the QR code in a luminance plane `stride` bytes wide, or null when there is none. */
    fun decode(luminance: ByteArray, stride: Int, width: Int, height: Int): String? = try {
        val source = PlanarYUVLuminanceSource(luminance, stride, height, 0, 0, width, height, false)
        reader.decodeWithState(BinaryBitmap(HybridBinarizer(source))).text
    } catch (_: NotFoundException) {
        // No code in this frame: the next one is tried.
        null
    } finally {
        reader.reset()
    }
}

/**
 * The scan page of the mockup: the camera in a rounded frame, four corners that only hint where
 * to put the code, and a way to paste the link instead. A code that is a link of Leaf's makes the
 * corners close in for a moment before [onLink] is called; one that is not is ignored, not reported.
 */
@Composable
fun ScanView(onLink: (String) -> Unit, onPaste: () -> Unit, onBack: () -> Unit) {
    val context = LocalContext.current
    var allowed by remember {
        mutableStateOf(
            ContextCompat.checkSelfPermission(context, Manifest.permission.CAMERA) == PackageManager.PERMISSION_GRANTED,
        )
    }
    var refused by remember { mutableStateOf(false) }
    var locked by remember { mutableStateOf<String?>(null) }
    val ask = rememberLauncherForActivityResult(ActivityResultContracts.RequestPermission()) {
        allowed = it
        refused = !it
    }
    LaunchedEffect(Unit) { if (!allowed) ask.launch(Manifest.permission.CAMERA) }
    LaunchedEffect(locked) {
        val text = locked ?: return@LaunchedEffect
        kotlinx.coroutines.delay(200)
        onLink(text)
    }

    // The camera is the whole screen; what is drawn over it sits on a dark gradient, in white,
    // whatever the application's mode: it has to read on the image, not on the page.
    Box(Modifier.fillMaxSize().background(Color.Black)) {
        if (allowed) Camera({ if (locked == null) locked = it }, Modifier.fillMaxSize())
        if (refused) Text(
            Words.CAMERA_REFUSED, style = Leaf.type.body14, color = Color.White.copy(alpha = 0.8f),
            modifier = Modifier.align(Alignment.Center).padding(32.dp),
        ) else Corners(Modifier.align(Alignment.Center))

        Row(
            Modifier
                .align(Alignment.TopCenter)
                .fillMaxWidth()
                .background(Brush.verticalGradient(listOf(Color.Black.copy(alpha = 0.65f), Color.Transparent)))
                .statusBarsPadding()
                .height(72.dp)
                .padding(horizontal = 12.dp),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.spacedBy(8.dp),
        ) {
            Box(Modifier.size(44.dp).clickable(onClick = onBack), contentAlignment = Alignment.Center) {
                Glyph(R.drawable.ic_arrow_back, Color.White)
            }
            Text(Words.SCAN_TITLE, style = Leaf.type.title20, color = Color.White)
        }

        Column(
            Modifier
                .align(Alignment.BottomCenter)
                .fillMaxWidth()
                .background(Brush.verticalGradient(listOf(Color.Transparent, Color.Black.copy(alpha = 0.7f))))
                .navigationBarsPadding()
                .padding(start = 16.dp, end = 16.dp, top = 48.dp, bottom = 20.dp),
            verticalArrangement = Arrangement.spacedBy(14.dp),
        ) {
            Text(
                Words.SCAN_HINT, style = Leaf.type.body13, color = Color.White.copy(alpha = 0.85f),
                modifier = Modifier.fillMaxWidth(), textAlign = androidx.compose.ui.text.style.TextAlign.Center,
            )
            Row(
                Modifier
                    .fillMaxWidth()
                    .height(52.dp)
                    .clip(RoundedCornerShape(26.dp))
                    .background(Color.Black.copy(alpha = 0.45f))
                    .border(1.dp, Color.White.copy(alpha = 0.35f), RoundedCornerShape(26.dp))
                    .clickable(onClick = onPaste),
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.spacedBy(10.dp, Alignment.CenterHorizontally),
            ) {
                Glyph(R.drawable.ic_content_paste, Color.White, 22.dp)
                Text(Words.PASTE_INSTEAD, style = Leaf.type.label15, color = Color.White)
            }
        }
    }
}

/** Four corners and nothing else, and still: where to hold the code, not a box that moves. */
@Composable
private fun Corners(modifier: Modifier) {
    val color = Leaf.colors.accent
    Canvas(modifier.size(250.dp)) {
        val side = size.minDimension
        val arm = 44.dp.toPx()
        val stroke = Stroke(width = 4.dp.toPx(), cap = StrokeCap.Round, join = StrokeJoin.Round)
        val radius = 22.dp.toPx()
        fun corner(x: Float, y: Float, dx: Float, dy: Float) {
            val path = Path().apply {
                moveTo(x + dx * arm, y)
                lineTo(x + dx * radius, y)
                quadraticTo(x, y, x, y + dy * radius)
                lineTo(x, y + dy * arm)
            }
            drawPath(path, color, style = stroke)
        }
        corner(0f, 0f, 1f, 1f)
        corner(side, 0f, -1f, 1f)
        corner(0f, side, 1f, -1f)
        corner(side, side, -1f, -1f)
    }
}

@Composable
private fun Camera(onLink: (String) -> Unit, modifier: Modifier) {
    val context = LocalContext.current
    val owner = LocalLifecycleOwner.current
    val executor = remember { Executors.newSingleThreadExecutor() }
    var done by remember { mutableStateOf(false) }
    // The compatible mode draws the image in a texture, which fades, scales and slides with the
    // page around it; the default draws it in a surface of its own, which Compose cannot animate:
    // it stayed whole on screen and then vanished at once.
    val preview = remember { PreviewView(context).apply { implementationMode = PreviewView.ImplementationMode.COMPATIBLE } }

    DisposableEffect(owner) {
        val future = ProcessCameraProvider.getInstance(context)
        // The provider can answer after the page is gone: binding then would hold the camera for a screen no longer
        // there, and give an analyser to an executor already shut down.
        val screen = UntilDisposed()
        future.addListener(screen.guard {
            val provider = future.get()
            val analysis = ImageAnalysis.Builder()
                .setBackpressureStrategy(ImageAnalysis.STRATEGY_KEEP_ONLY_LATEST)
                .build()
            analysis.setAnalyzer(executor, QrAnalyzer { text ->
                if (!done && Link.read(text) != null) {
                    done = true
                    preview.post { onLink(text) }
                }
            })
            val view = Preview.Builder().build().also { it.surfaceProvider = preview.surfaceProvider }
            provider.unbindAll()
            provider.bindToLifecycle(owner, CameraSelector.DEFAULT_BACK_CAMERA, view, analysis)
        }, ContextCompat.getMainExecutor(context))
        onDispose {
            screen.dispose()
            if (future.isDone) future.get().unbindAll()
            executor.shutdown()
        }
    }
    AndroidView({ preview }, modifier)
}

/** What was asked of a thing that answers later is dropped if the screen it was asked for is gone when the answer comes. */
internal class UntilDisposed {
    private var gone = false

    fun dispose() { gone = true }

    fun guard(block: () -> Unit): Runnable = Runnable { if (!gone) block() }
}
