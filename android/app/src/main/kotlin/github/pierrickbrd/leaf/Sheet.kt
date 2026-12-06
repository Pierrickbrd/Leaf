package github.pierrickbrd.leaf

import androidx.compose.runtime.setValue
import androidx.compose.runtime.getValue
import android.graphics.Insets
import android.view.WindowInsets as PlatformInsets
import android.view.WindowInsetsAnimationControlListener
import android.view.WindowInsetsAnimationController
import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.core.Animatable
import androidx.compose.animation.core.FastOutSlowInEasing
import androidx.compose.animation.core.Spring
import androidx.compose.animation.core.spring
import androidx.compose.animation.core.tween
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.slideInVertically
import androidx.compose.animation.slideOutVertically
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.gestures.Orientation
import androidx.compose.foundation.gestures.draggable
import androidx.compose.foundation.gestures.rememberDraggableState
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxScope
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.verticalScroll
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.ime
import androidx.compose.foundation.layout.imePadding
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.offset
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.platform.LocalSoftwareKeyboardController
import androidx.compose.ui.platform.LocalView
import androidx.compose.ui.unit.IntOffset
import androidx.compose.ui.unit.dp
import kotlinx.coroutines.CoroutineStart
import kotlinx.coroutines.launch
import kotlin.math.roundToInt

/** How many sheets are up at the moment: what the shell's bar looks at to leave the way. */
object SheetCover {
    var open by mutableIntStateOf(0)
}

/**
 * A sheet that rises from the bottom over a veil, for whatever [content] asks. It sits on the
 * keyboard when there is one, and it is left by its handle pulled down — the keyboard goes down
 * first, under the finger, and only a pull past it closes the sheet — or by a touch outside it,
 * on the veil, which is always so for every sheet — or by whatever [onClose] the content wires to
 * its own buttons and to Back. A touch on the handle closes nothing.
 */
@Composable
fun BoxScope.LeafSheet(visible: Boolean, onClose: () -> Unit, content: @Composable ColumnScope.() -> Unit) {
    // The floating bar of the shell is drawn over the screen that hosts this sheet, so a sheet
    // would rise *under* it, its buttons hidden and the bar still answering touches through the
    // veil. The shell reads this count and takes the bar away for as long as any sheet is up.
    DisposableEffect(visible) {
        if (visible) SheetCover.open++
        onDispose { if (visible) SheetCover.open-- }
    }
    AnimatedVisibility(visible, enter = fadeIn(tween(220)), exit = fadeOut(tween(180))) {
        val keyboard = LocalSoftwareKeyboardController.current
        Box(Modifier.fillMaxSize().background(Color.Black.copy(alpha = 0.35f)).clickable(
            interactionSource = remember { MutableInteractionSource() }, indication = null,
        ) { keyboard?.hide(); onClose() })
    }
    // Held here, outside what is animated in and out: a sheet pulled down and let go closes with the
    // distance it was pulled still on it, and the exit then only fades what is already out of sight.
    // Kept inside the body, it was drawn again at its resting place for the exit and went up, then
    // down once more.
    val pull = remember { Animatable(0f) }
    LaunchedEffect(visible) { if (visible) pull.snapTo(0f) }
    AnimatedVisibility(
        visible,
        modifier = Modifier.align(Alignment.BottomCenter).imePadding(),
        enter = slideInVertically(tween(320, easing = FastOutSlowInEasing)) { it },
        // The keyboard going away already lowers the sheet (imePadding): a full slide on top of
        // it made the sheet outrun the keyboard, so it only sinks a little while it fades.
        exit = if (pull.value > 0f) fadeOut(tween(120))
        else fadeOut(tween(200)) + slideOutVertically(tween(200, easing = FastOutSlowInEasing)) { it / 8 },
    ) {
        SheetBody(pull, onClose, content)
    }
}

@Composable
private fun SheetBody(pull: Animatable<Float, androidx.compose.animation.core.AnimationVector1D>, onClose: () -> Unit, content: @Composable ColumnScope.() -> Unit) {
    val view = LocalView.current
    val density = LocalDensity.current
    val scope = rememberCoroutineScope()
    // Read from Compose's own inset: the root insets of the view were stale here, said no
    // keyboard while one was up, and the sheet then went down alone over it.
    val imeUp by rememberUpdatedState(WindowInsets.ime.getBottom(LocalDensity.current) > 0)
    // Without a keyboard to take along, the sheet itself follows the finger (`pull`, held by the caller).
    // With one, the keyboard does: its own inset is driven by the finger, and the sheet, which
    // rests on that inset, goes down with it — the two never part.
    var grip by remember { mutableStateOf<WindowInsetsAnimationController?>(null) }
    var pulled by remember { mutableFloatStateOf(0f) }
    // Decided once, when the finger goes down: deciding at every movement threw the sheet off the
    // screen the moment the keyboard, pulled to the bottom, stopped counting as shown.
    var carrying by remember { mutableStateOf(false) }
    var travel by remember { mutableFloatStateOf(0f) }

    fun carry() {
        val held = grip ?: return
        val shown = held.shownStateInsets.bottom
        val hidden = held.hiddenStateInsets.bottom
        val bottom = (shown - pulled.roundToInt()).coerceIn(hidden, shown)
        held.setInsetsAndAlpha(Insets.of(0, 0, 0, bottom), 1f, (shown - bottom).toFloat() / (shown - hidden).coerceAtLeast(1))
    }

    val drag = rememberDraggableState { delta ->
        pulled = (pulled + delta).coerceAtLeast(0f)
        if (carrying) carry()
        // Past the keyboard's whole travel, the sheet itself goes on down with the finger.
        // At once, under the finger: a coroutine launched per movement put the sheet behind it, and
        // what the release then started from was not where the sheet was drawn.
        scope.launch(start = CoroutineStart.UNDISPATCHED) { pull.snapTo(if (carrying) (pulled - travel).coerceAtLeast(0f) else pulled) }
    }

    fun startCarrying() {
        pulled = 0f
        carrying = imeUp
        travel = 0f
        if (!imeUp) return
        view.windowInsetsController?.controlWindowInsetsAnimation(
            PlatformInsets.Type.ime(), -1, null, null,
            object : WindowInsetsAnimationControlListener {
                override fun onReady(controller: WindowInsetsAnimationController, types: Int) {
                    grip = controller
                    travel = (controller.shownStateInsets.bottom - controller.hiddenStateInsets.bottom).toFloat()
                    carry()
                }
                override fun onFinished(controller: WindowInsetsAnimationController) { grip = null }
                override fun onCancelled(controller: WindowInsetsAnimationController?) { grip = null }
            },
        )
    }

    // Three places, and a pull goes through them in order: the sheet over the keyboard; the sheet
    // at the bottom with the keyboard put away; the sheet closed. The keyboard is the first thing
    // the finger takes down, and only what is pulled past it closes the sheet.
    fun letGo(velocity: Float) {
        val past = if (carrying) (pulled - travel).coerceAtLeast(0f) else pulled
        // Far enough, or thrown down: a short pull that lets go brings the sheet back, without bouncing.
        val closing = past > with(density) { 64.dp.toPx() } || (past > 0f && velocity > 1500f)
        // Let go with the keyboard more than half down: it goes on down and stays away.
        if (carrying) grip?.finish(pulled < travel / 2 && !closing)
        grip = null
        if (closing) {
            // Goes on down from where the finger left it, off the screen, and only then closes:
            // closing at once handed the sheet to its exit animation, which drew it again at its
            // resting place and let it fade there — a jump back up under a finger already gone.
            scope.launch(start = CoroutineStart.UNDISPATCHED) {
                pull.snapTo(past)
                pull.animateTo(past + view.height.toFloat(), tween(180, easing = FastOutSlowInEasing))
                onClose()
            }
        } else scope.launch(start = CoroutineStart.UNDISPATCHED) {
            pull.snapTo(past)
            pull.animateTo(0f, spring(dampingRatio = Spring.DampingRatioNoBouncy, stiffness = Spring.StiffnessMedium))
        }
        pulled = 0f
    }

    Column(
        Modifier
            .offset { IntOffset(0, pull.value.roundToInt()) }
            .fillMaxWidth()
            .background(Leaf.colors.surface, RoundedCornerShape(topStart = 24.dp, topEnd = 24.dp))
            .navigationBarsPadding()
            .padding(start = 16.dp, end = 16.dp, top = 12.dp, bottom = 16.dp),
        verticalArrangement = Arrangement.spacedBy(12.dp),
    ) {
        Box(
            Modifier.fillMaxWidth().height(28.dp)
                .draggable(drag, Orientation.Vertical, onDragStarted = { startCarrying() }, onDragStopped = { letGo(it) }),
            contentAlignment = Alignment.Center,
        ) { Box(Modifier.size(36.dp, 4.dp).background(Leaf.colors.rule, RoundedCornerShape(2.dp))) }
        // A sheet taller than the screen (a volume's chapters) scrolls under its handle instead of leaving it.
        val room = (androidx.compose.ui.platform.LocalConfiguration.current.screenHeightDp * 0.82f).dp
        Column(
            Modifier.heightIn(max = room).verticalScroll(androidx.compose.foundation.rememberScrollState()),
            verticalArrangement = Arrangement.spacedBy(12.dp),
        ) { content() }
    }
}
