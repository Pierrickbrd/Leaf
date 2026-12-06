package github.pierrickbrd.leaf

import android.content.Context

/**
 * The language of the application, chosen here and not by the phone: the phone's may be one Leaf was
 * not translated into, and the person who reads a manga in Japanese may want the menus in French.
 * An empty tag follows the phone, and the French of the source when the phone speaks another language.
 */
object Language {
    /** The tag of each language, with its name in its own language: a list is read by someone who may not read the current one. */
    val all: List<Pair<String, String>> = listOf(
        "fr" to "Français", "en" to "English", "de" to "Deutsch", "es" to "Español", "it" to "Italiano",
        "ja" to "日本語", "nl" to "Nederlands", "pt-BR" to "Português (Brasil)", "pt-PT" to "Português (Portugal)",
    )

    private fun file(context: Context) = context.getSharedPreferences("appearance", Context.MODE_PRIVATE)

    fun tag(context: Context): String = file(context).getString("language", "").orEmpty()

    fun choose(context: Context, tag: String) { file(context).edit().putString("language", tag).apply() }

    /** [base] seen in the chosen language, and the words read through it from now on. */
    fun wrap(base: Context): Context {
        val wrapped = Strings.inLanguage(base, tag(base))
        Strings.use(wrapped)
        return wrapped
    }
}
