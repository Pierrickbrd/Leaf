package github.pierrickbrd.leaf

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotEquals
import org.junit.Assert.assertNull
import org.junit.Rule
import org.junit.Test

/** The words that depend on a choice — a status, a colour, a noun, how a link ended — each choice with its own sentence. */
class WordsChoicesTest {
    @get:Rule val french = French()

    @Test fun every_status_and_every_colour_of_the_palette_has_a_name_of_its_own_and_an_unknown_one_is_said_as_it_comes() {
        val statuses = listOf("ongoing", "completed", "hiatus", "cancelled").map(Words::statusWord)
        assertEquals(4, statuses.toSet().size)
        assertEquals("unknown", Words.statusWord("unknown"))
        val colours = listOf("terre-cuite", "ocre", "rose-poudre", "prune", "lavande", "ardoise", "brume", "sable").map(Words::paletteName)
        assertEquals(8, colours.toSet().size)
        assertEquals(Words.paletteName("sable"), Words.paletteName("a colour nobody named"))
    }

    @Test fun what_a_series_holds_is_counted_in_the_noun_of_its_medium() {
        for (noun in Noun.entries) {
            assertEquals(Words.seriesCount(3, 0, noun) + " · " + Strings.plural(R.plurals.read_n, 2), Words.seriesCount(3, 2, noun))
            assertEquals(Words.seriesCount(3, 0, noun) + " · " + Strings.plural(R.plurals.sagas_n, 2), Words.seriesSagas(3, 2, noun))
        }
        assertNotEquals(Words.seriesCount(3, 0, Noun.Volume), Words.seriesCount(3, 0, Noun.Chapter))
    }

    @Test fun every_way_a_link_ends_is_said_but_success() {
        assertNull(Words.said(Linked.Done("k", "Liseuse")))
        assertEquals(Words.NAME_NOT_ACCEPTED, Words.said(Linked.NameNotAccepted))
        assertEquals(Words.LINK_NO_LONGER_VALID, Words.said(Linked.NoLongerValid))
        assertEquals(Words.CERTIFICATE_MISMATCH, Words.said(Linked.WrongCertificate))
        assertEquals(Words.NO_LIBRARY_ANSWERS, Words.said(Linked.NobodyAnswers))
        assertEquals(Words.nameTaken("Liseuse"), Words.said(Linked.NameTaken("Liseuse")))
        assertEquals(Words.tooManyTries(30), Words.said(Linked.TooManyTries(30)))
    }

    @Test fun the_next_volume_is_named_by_its_number_or_not_at_all() {
        assertEquals(Words.READER_NEXT_OTHER, Words.readerNextUp(false, null))
        assertNotEquals(Words.readerNextUp(false, 4.0), Words.readerNextUp(true, 4.0))
    }
}
