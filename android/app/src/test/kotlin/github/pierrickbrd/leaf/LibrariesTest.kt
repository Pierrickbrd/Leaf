package github.pierrickbrd.leaf

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test

class LibrariesTest {
    @Test
    fun the_personal_library_is_found_among_the_listed_ones_with_its_state_and_colour() {
        val body = """{"libraries":[{"id":"common","kind":"common","state":"open"},
            {"id":"personal:p1","kind":"personal","state":"locked","color":"prune"}]}"""
        val all = Libraries.parse(body)!!
        assertEquals(2, all.size)
        val mine = all.first { it.personal }
        assertEquals("personal:p1", mine.id)
        assertEquals(LibraryState.Locked, mine.state)
        assertEquals("prune", mine.color)
    }

    @Test
    fun a_profile_with_no_right_to_one_is_listed_the_common_library_alone() {
        val all = Libraries.parse("""{"libraries":[{"id":"common","kind":"common","state":"open"}]}""")!!
        assertEquals(null, all.firstOrNull { it.personal })
    }

    @Test
    fun an_unknown_state_is_taken_as_locked_rather_than_open() {
        assertEquals(LibraryState.Locked, LibraryState.of("something new"))
    }

    @Test
    fun a_body_that_is_not_the_list_is_nothing_rather_than_a_crash() {
        assertNull(Libraries.parse("not json"))
    }

    @Test
    fun every_palette_the_server_may_be_told_has_both_modes_and_a_name() {
        assertEquals(8, Palettes.all.size)
        Palettes.all.forEach { assert(it.name.isNotEmpty() && it.id.matches(Regex("[a-z0-9-]+"))) { it.id } }
    }

    @Test
    fun a_library_the_server_closed_while_nobody_looked_sends_the_phone_back() {
        val locked = Library("personal:p1", true, LibraryState.Locked, null)
        val open = locked.copy(state = LibraryState.Open)
        assertEquals(true, Libraries.closedBehindUs(true, locked))
        assertEquals(false, Libraries.closedBehindUs(true, open))
        // Not inside, or no answer from the server: nothing to leave.
        assertEquals(false, Libraries.closedBehindUs(false, locked))
        assertEquals(false, Libraries.closedBehindUs(true, null))
    }

    @Test
    fun an_unlock_is_still_opening_when_the_server_says_so_or_says_nothing() {
        assertEquals(true, Libraries.stillOpening(Reply.Answered(202, "", null)))
        assertEquals(true, Libraries.stillOpening(Reply.NobodyAnswers))
        // Open, refused, or blocked: answered, and not waited for.
        assertEquals(false, Libraries.stillOpening(Reply.Answered(204, "", null)))
        assertEquals(false, Libraries.stillOpening(Reply.Answered(401, "", null)))
        assertEquals(false, Libraries.stillOpening(Reply.Answered(429, "", 30)))
        assertEquals(false, Libraries.stillOpening(Reply.WrongCertificate))
    }
}
