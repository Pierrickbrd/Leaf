package github.pierrickbrd.leaf

import android.content.Context
import android.content.res.Configuration
import androidx.annotation.PluralsRes
import androidx.annotation.StringRes
import java.util.Locale

/**
 * Where [Words] reads its text: the resources of the language the person chose. [Source] is a seam,
 * not a convenience: the unit tests run without Android, and give it the French file itself, so what
 * they assert is the sentence that ships.
 */
object Strings {
    interface Source {
        fun string(@StringRes id: Int, args: Array<out Any>): String
        fun plural(@PluralsRes id: Int, count: Int, args: Array<out Any>): String
        val locale: Locale
    }

    private class OfContext(val context: Context) : Source {
        override fun string(id: Int, args: Array<out Any>) = context.getString(id, *args)
        override fun plural(id: Int, count: Int, args: Array<out Any>) =
            context.resources.getQuantityString(id, count, *args)
        override val locale: Locale get() = context.resources.configuration.locales[0]
    }

    @Volatile private var source: Source? = null

    /** The context the words are read through; call it with the one [Language.wrap] made. */
    fun use(context: Context) { source = OfContext(context) }

    fun use(source: Source) { this.source = source }

    private fun now() = checkNotNull(source) { "Strings.use was not called before the first word." }

    val locale: Locale get() = now().locale

    fun get(@StringRes id: Int): String = now().string(id, emptyArray())
    fun fmt(@StringRes id: Int, vararg args: Any): String = now().string(id, args)

    /** « 12 tomes »: the plural resource gets the count first, then whatever else it names. */
    fun plural(@PluralsRes id: Int, count: Int, vararg more: Any): String = now().plural(id, count, arrayOf<Any>(count, *more))

    /** A configuration context for [tag] (« de », « pt-BR »), or the one given when it is empty. */
    fun inLanguage(base: Context, tag: String?): Context {
        if (tag.isNullOrEmpty()) return base
        val configuration = Configuration(base.resources.configuration)
        configuration.setLocale(Locale.forLanguageTag(tag))
        return base.createConfigurationContext(configuration)
    }
}
