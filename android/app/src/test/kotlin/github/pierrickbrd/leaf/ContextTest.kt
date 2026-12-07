package github.pierrickbrd.leaf

import android.content.Context
import androidx.test.core.app.ApplicationProvider
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Assert.assertSame
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner

/** What lives in the phone's own storage and resources: the theme, the language, and the words read through them. */
@RunWith(RobolectricTestRunner::class)
class ContextTest {
    private val context: Context get() = ApplicationProvider.getApplicationContext()

    @Test fun the_theme_is_kept_and_an_unknown_word_is_the_phones_own() {
        val store = ThemeStore(context)
        assertEquals(ThemeChoice.System, store.choice)
        store.choice = ThemeChoice.Dark
        assertEquals(ThemeChoice.Dark, ThemeStore(context).choice)
        assertEquals(ThemeChoice.System, ThemeChoice.of("sepia"))
        assertEquals(ThemeChoice.System, ThemeChoice.of(null))
    }

    @Test fun the_language_is_chosen_here_and_the_words_follow_it() {
        assertEquals("", Language.tag(context))
        Language.choose(context, "de")
        assertEquals("de", Language.tag(context))
        val wrapped = Language.wrap(context)
        assertEquals("de", Strings.locale.language)
        assertEquals("Deutsch", Language.all.first { it.first == "de" }.second)
        Language.choose(context, "")
        assertSame("no tag follows the phone", context, Strings.inLanguage(context, ""))
        assertSame(context, Strings.inLanguage(context, null))
        assertEquals("fr", Strings.inLanguage(context, "fr").resources.configuration.locales[0].language)
        assertEquals("de", wrapped.resources.configuration.locales[0].language)
        // The German of this test stayed the words of whichever test came next in the same JVM.
        Strings.use(FrenchStrings)
    }

    @Test fun a_word_and_a_plural_are_read_from_the_resources_that_ship() {
        Strings.use(context)
        val one = Strings.plural(R.plurals.noun_album, 1)
        val many = Strings.plural(R.plurals.noun_album, 12)
        assertEquals("1 album", one)
        assertEquals("12 albums", many)
        assertTrue(Strings.fmt(R.string.failure_after, "IOException", 3).contains("IOException"))
    }
}
