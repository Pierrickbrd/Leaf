package github.pierrickbrd.leaf

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class ProfilesTest {
    @get:org.junit.Rule val french = French()

    private fun answer(active: String, kept: Boolean = false, choosing: Boolean = false, held: Boolean = false, code: String = "none") = """
        {"profiles":[
          {"id":"default","name":"Principal","color":"emeraude","kind":"principal","rights":{"import":true,"edit":true,"delete":true}},
          {"id":"a","name":"Camille","color":"prune","kind":"reader","rights":{"import":false,"edit":false,"delete":false}},
          {"id":"b","name":"Enfants","color":"ambre","kind":"restricted","maxAge":12,"rights":{"import":false,"edit":false,"delete":false}}
        ],"active":"$active","kept":$kept,"choosing":$choosing,"held":$held,"code":"$code"}
    """

    private fun seating(text: String) = Profiles.parse(text)!!

    @Test fun the_profiles_and_where_the_device_sits_are_read() {
        val seating = seating(answer("default"))
        assertEquals(listOf("Principal", "Camille", "Enfants"), seating.profiles.map { it.name })
        assertEquals(listOf(Kind.Principal, Kind.Reader, Kind.Restricted), seating.profiles.map { it.kind })
        assertEquals(12, seating.profiles[2].maxAge)
        assertNull(seating.profiles[1].maxAge)
        assertEquals("Principal", seating.current?.name)
    }

    @Test fun a_word_it_was_not_taught_is_the_narrowest_and_a_broken_answer_is_none() {
        assertEquals(Kind.Restricted, Kind.of("guest"))
        assertNull(Profiles.parse("<html>"))
        assertNull(Profiles.parse("""{"profiles":[]}"""))
    }

    @Test fun who_reads_is_asked_when_there_is_a_choice_and_the_device_has_not_kept_one() {
        assertTrue(seating(answer("default")).asksWhoReads)
        assertFalse("kept: opens on it without asking", seating(answer("default", kept = true)).asksWhoReads)
        assertFalse("on a restricted profile it is not asked, it is held", seating(answer("b")).asksWhoReads)
        assertTrue("its profile was deleted", seating(answer("default", choosing = true)).asksWhoReads)
        assertTrue("held out of a restricted one", seating(answer("default", held = true)).asksWhoReads)
    }

    @Test fun a_server_with_one_profile_asks_until_the_device_keeps_it() {
        val only = """{"profiles":[{"id":"default","name":"Principal","color":"emeraude","kind":"principal","rights":{}}],
            "active":"default","kept":false,"choosing":false,"held":false,"code":"none"}"""
        assertTrue(seating(only).asksWhoReads)
        assertFalse(seating(only.replace("\"kept\":false", "\"kept\":true")).asksWhoReads)
    }

    @Test fun leaving_a_restricted_profile_asks_the_code_for_every_tile() {
        val seating = seating(answer("b", code = "restricted"))
        assertTrue(seating.locked)
        assertTrue(seating.profiles.all { seating.needsCode(it) })
    }

    @Test fun going_to_a_restricted_profile_or_a_reader_is_free_from_the_principal() {
        val seating = seating(answer("default", code = "restricted"))
        assertFalse(seating.needsCode(seating.profiles[1]))
        assertFalse(seating.needsCode(seating.profiles[2]))
    }

    @Test fun the_principal_is_guarded_only_when_the_code_guards_everything() {
        val onReader = seating(answer("a", code = "everything"))
        assertTrue(onReader.needsCode(onReader.profiles[0]))
        assertFalse(seating(answer("a", code = "restricted")).needsCode(onReader.profiles[0]))
        val kept = seating(answer("default", kept = true, code = "everything"))
        assertFalse("a device that keeps the principal opens on it", kept.needsCode(kept.profiles[0]))
    }

    @Test fun the_line_under_a_name_says_what_the_profile_is() {
        val s = seating(answer("default"))
        assertEquals("Principal · vous", Words.profileNote(s.profiles[0], true))
        assertEquals("", Words.profileNote(s.profiles[1], false))
        assertEquals("vous", Words.profileNote(s.profiles[1], true))
        assertEquals("Jusqu’à 12 ans", Words.profileNote(s.profiles[2], false))
        assertNotNull(Profiles.tint("ambre", true))
    }

    @Test fun a_reader_is_sent_without_age_and_with_the_rights_ticked() {
        val body = Profiles.draftBody(Draft("Léa", "azur"))
        assertEquals("reader", body.getString("kind"))
        assertFalse(body.has("maxAge"))
        assertFalse(body.has("born"))
        assertTrue(body.has("rights"))
        assertFalse(body.getJSONObject("rights").getBoolean("edit"))
        assertFalse(body.has("code"))
    }

    @Test fun a_restricted_profile_carries_its_birth_month_and_the_code_twice_but_no_rights() {
        val body = Profiles.draftBody(
            Draft("Max", "terre", Kind.Restricted, "2018-05", import = true, code = "1234", codeAgain = "1234"),
        )
        assertEquals("restricted", body.getString("kind"))
        assertEquals("2018-05", body.getString("born"))
        assertFalse(body.has("maxAge"))
        assertFalse(body.has("rights"))
        assertEquals("1234", body.getString("code"))
        assertEquals("1234", body.getString("codeAgain"))
    }

    @Test fun the_age_is_worked_out_from_the_month_like_the_server_does() {
        val today = java.time.YearMonth.of(2026, 12)
        assertEquals(10, Profiles.ageOf(2016, 12, today))
        assertEquals(9, Profiles.ageOf(2016, 12, java.time.YearMonth.of(2026, 11)))
        assertEquals(10, Profiles.ageOf(2016, 1, today))
        assertEquals("2016-12", Profiles.bornFor(10, today))
        assertEquals("0999-01", Profiles.born(999, 1))
    }

    @Test fun the_palette_has_sixteen_colours_each_of_which_has_a_tint() {
        assertEquals(16, Profiles.colors.size)
        assertEquals(16, Profiles.colors.map { Profiles.tint(it, false) }.toSet().size)
    }
}
