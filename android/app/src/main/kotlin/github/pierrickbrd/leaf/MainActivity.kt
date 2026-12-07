package github.pierrickbrd.leaf

import android.graphics.Color as AndroidColor
import android.content.Intent
import android.os.Build
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.SystemBarStyle
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.compose.foundation.isSystemInDarkTheme
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue

class MainActivity : ComponentActivity() {
    private val opened = mutableStateOf("")

    override fun attachBaseContext(newBase: android.content.Context) {
        super.attachBaseContext(Language.wrap(newBase))
    }

    // The activity is single-task: a link opened while it runs arrives here, not in onCreate.
    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        opened.value = intent.dataString.orEmpty()
    }

    // Left for good — the back key, a close from the system — and not turned for a rotation: a library
    // still unlocked on the server when nobody is in the application any more stays so for thirty minutes.
    // Swiped away from the recent applications, Android runs nothing, and the thirty minutes are the net.
    override fun onDestroy() {
        if (isFinishing) Session.lockIfOpen()
        super.onDestroy()
    }

    override fun onSaveInstanceState(outState: Bundle) {
        super.onSaveInstanceState(outState)
        outState.putString(OPENED, opened.value)
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        val store = ThemeStore(this)
        // Debug builds only: `am start --es theme dark|light|system` picks the mode of this
        // application for this launch, without touching the phone's own and without saving it.
        val forced = if (BuildConfig.DEBUG) intent.getStringExtra("theme") else null
        val first = if (forced != null) ThemeChoice.of(forced) else store.choice
        val bond = Bond(this)
        // A `leaf://` link opened from outside fills the field; nothing is sent until it is
        // confirmed, since the name of this device is still to be seen. Read once, at the launch: the activity is
        // remade by a change of language, theme or text size, and the link of a launch long past came back with
        // it, looked at again on the page where a link is made (7 December 2026).
        // The link still waiting is kept across the remaking, and not looked at again (LinkScreen remembers it was).
        opened.value = savedInstanceState?.getString(OPENED) ?: intent.dataString.orEmpty()
        setContent {
            var choice by remember { mutableStateOf(first) }
            // The colour of the personal library being read, if one is: the whole theme takes it.
            var personal by remember { mutableStateOf<String?>(null) }
            val dark = when (choice) {
                ThemeChoice.Dark -> true
                ThemeChoice.Light -> false
                ThemeChoice.System -> isSystemInDarkTheme()
            }
            // The icons of the status and navigation bars follow the mode of this application,
            // not the phone's: dark icons on a light page even when the phone is dark.
            LaunchedEffect(dark) {
                enableEdgeToEdge(
                    statusBarStyle = SystemBarStyle.auto(
                        AndroidColor.TRANSPARENT, AndroidColor.TRANSPARENT, detectDarkMode = { dark },
                    ),
                    navigationBarStyle = SystemBarStyle.auto(
                        AndroidColor.TRANSPARENT, AndroidColor.TRANSPARENT, detectDarkMode = { dark },
                    ),
                )
                // With three buttons, Android lays a veil under them unless told not to — and
                // `enableEdgeToEdge` has just asked for it again, hence this comes after it: the
                // page runs to the bottom of the screen, the buttons sit over it.
                window.isNavigationBarContrastEnforced = false
            }
            LeafTheme(dark = dark, personal = personal) {
                App(bond, opened.value, Build.MODEL, choice, onPersonal = { personal = it }) { choice = it; store.choice = it }
            }
        }
    }

    private companion object { const val OPENED = "opened" }
}
