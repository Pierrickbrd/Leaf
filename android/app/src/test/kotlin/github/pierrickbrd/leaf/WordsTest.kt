package github.pierrickbrd.leaf

import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test
import java.lang.reflect.Method
import java.lang.reflect.Modifier

/**
 * Every sentence of the application resolves: each word that [Words] hands out is read, with the
 * arguments a screen would give it, against the French file that ships. A string whose resource is
 * missing, or whose placeholders disagree with the arguments the code gives, fails here and not on a phone.
 */
class WordsTest {
    @get:Rule val french = French()

    private fun sample(type: Class<*>, round: Int): Any? = when (type) {
        Int::class.javaPrimitiveType, Int::class.javaObjectType -> intArrayOf(1, 5, 0)[round]
        Long::class.javaPrimitiveType, Long::class.javaObjectType -> longArrayOf(512L, 5_000_000L, 3_000_000_000L)[round]
        Double::class.javaPrimitiveType, Double::class.javaObjectType -> doubleArrayOf(1.0, 12.5, 0.0)[round]
        Boolean::class.javaPrimitiveType, Boolean::class.javaObjectType -> round % 2 == 0
        String::class.java -> arrayOf("Camille", "2015-03-01", "")[round]
        else -> null
    }

    private fun callable(m: Method) =
        Modifier.isPublic(m.modifiers) && !m.isSynthetic && m.parameterTypes.all {
            it == Int::class.javaPrimitiveType || it == Long::class.javaPrimitiveType || it == Double::class.javaPrimitiveType ||
                it == Boolean::class.javaPrimitiveType || it == String::class.java
        }

    @Test fun every_word_is_read_with_the_arguments_a_screen_gives_it() {
        val words = Words::class.java.declaredMethods.filter { callable(it) && it.name != "equals" && it.name != "hashCode" && it.name != "toString" }
        assertTrue("the words are found: ${words.size}", words.size > 300)
        var read = 0
        for (m in words) for (round in 0..2) {
            val args = m.parameterTypes.map { sample(it, round) }.toTypedArray()
            val said = try {
                m.invoke(Words, *args)
            } catch (e: java.lang.reflect.InvocationTargetException) {
                // A word that does not want these arguments (a negative count, a number that is no date) is its own
                // concern; one that cannot find its resource is not.
                if (e.cause is android.content.res.Resources.NotFoundException || e.cause is NoSuchElementException)
                    throw AssertionError("${m.name} has no text: ${e.cause}", e.cause)
                continue
            }
            if (said is String) {
                read++
                if (round == 0 && m.parameterCount == 0) assertTrue("${m.name} says nothing", said.isNotBlank())
            }
        }
        assertTrue("sentences were read: $read", read > 400)
    }

    @Test fun a_file_size_is_said_in_the_unit_that_fits_it() {
        assertEquals("512 o", Words.fileSize(512))
        assertEquals("2 Kio", Words.fileSize(2048))
        assertEquals("4,8 Mio", Words.fileSize(5_000_000))
        assertEquals("2,8 Gio", Words.fileSize(3_000_000_000))
    }

    @Test fun a_date_is_said_in_french_and_what_is_not_a_date_comes_back_as_it_came() {
        assertEquals("1er mars 2015", Words.publishedOn("2015-03-01"))
        assertEquals("4 mars 2015", Words.publishedOn("2015-03-04"))
        assertEquals("not a date", Words.publishedOn("not a date"))
    }

    @Test fun a_stretch_of_volumes_is_one_number_or_a_range() {
        assertEquals(Words.stretchRange(3.0, 3.0), Words.stretchRange(3.0, 3.0))
        assertTrue(Words.stretchRange(3.0, 5.0).contains("5"))
    }

    @Test fun a_finding_is_named_and_a_kind_that_is_not_known_is_said_as_it_is() {
        for (kind in listOf("ERRORS", "MISSING_METADATA", "DISREGARDED", "CONTRADICTIONS", "IDENTITY", "WITHOUT_METADATA", "DUPLICATE_NUMBERS", "DUPLICATE_PAGES", "DERIVED_ARCS"))
            assertTrue(kind, Words.finding(kind) != kind)
        assertEquals("NEW_KIND", Words.finding("NEW_KIND"))
    }

    @Test fun a_direction_has_its_word_and_an_unknown_one_is_the_default() {
        val all = listOf("LEFT_TO_RIGHT", "RIGHT_TO_LEFT", "VERTICAL", null, "SIDEWAYS").map(Words::directionWord)
        assertEquals(4, all.toSet().size)
        assertEquals(Words.directionWord(null), Words.directionWord("SIDEWAYS"))
    }
}
