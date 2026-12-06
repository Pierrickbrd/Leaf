package github.pierrickbrd.leaf

import android.content.Context

/**
 * The three modes of the application: the phone's own, dark, or light.
 *
 * It lives in this application alone. Nothing here, now or later, may change the phone's theme:
 * that belongs to the person, and every other application on it would follow. So it is only a
 * value this application reads to pick its colours — never `UiModeManager`, never the system's
 * settings, never a command run from outside.
 */
enum class ThemeChoice(val word: String) {
    System("system"),
    Dark("dark"),
    Light("light");

    companion object {
        /** A word read back, or the phone's own mode when it is unknown. */
        fun of(word: String?): ThemeChoice = entries.firstOrNull { it.word == word } ?: System
    }
}

/** What the person chose, kept on this device in the application's own private storage. */
class ThemeStore(context: Context) {
    private val file = context.getSharedPreferences("appearance", Context.MODE_PRIVATE)

    var choice: ThemeChoice
        get() = ThemeChoice.of(file.getString(KEY, null))
        set(value) = file.edit().putString(KEY, value.word).apply()

    private companion object {
        const val KEY = "theme"
    }
}
