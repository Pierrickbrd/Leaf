package github.pierrickbrd.leaf

import org.json.JSONObject
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test

class SharedReadingTest {

    @Test
    fun a_choice_written_over_what_the_server_holds_keeps_the_keys_of_the_desktop() {
        val held = JSONObject("""{"layout":"double","fit":"width","volumesAsGrid":true,"backdrop":"white","motion":"fade","later":{"a":1}}""")
        val sent = SharedReading.merged(held, Backdrop.Grey, PageChange.Instant)
        assertEquals("grey", sent.getString("backdrop"))
        assertEquals("instant", sent.getString("motion"))
        // What this phone does not share is the desktop's and goes back as it was found, even a key it has never heard of.
        assertEquals("double", sent.getString("layout"))
        assertEquals("width", sent.getString("fit"))
        assertEquals(true, sent.getBoolean("volumesAsGrid"))
        assertEquals(1, sent.getJSONObject("later").getInt("a"))
        // The object the server held is not changed by the sum.
        assertEquals("white", held.getString("backdrop"))
    }

    @Test
    fun a_profile_that_wrote_nothing_leaves_the_phone_its_own_choices() {
        val nothing = JSONObject("{}")
        assertNull(SharedReading.backdropOf(nothing))
        assertNull(SharedReading.changeOf(nothing))
    }

    @Test
    fun a_word_this_version_does_not_know_is_no_answer() {
        val held = JSONObject("""{"backdrop":"sepia","motion":"curl"}""")
        assertNull(SharedReading.backdropOf(held))
        assertNull(SharedReading.changeOf(held))
    }

    @Test
    fun the_words_of_the_desktop_are_read() {
        val held = JSONObject("""{"backdrop":"grey","motion":"fade"}""")
        assertEquals(Backdrop.Grey, SharedReading.backdropOf(held))
        assertEquals(PageChange.Fade, SharedReading.changeOf(held))
    }

    @Test
    fun an_answer_that_is_not_an_object_is_not_taken() {
        assertNull(SharedReading.parse("not json"))
        assertNull(SharedReading.parse("[1]"))
    }
}
