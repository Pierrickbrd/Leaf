package github.pierrickbrd.leaf

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

/** What the reader tells the server for a page, the desktop's `Reader::write` word for word. */
class ReaderRecordTest {
    @Test
    fun a_page_forward_says_only_the_page() {
        val body = ReaderModel.record(10, 40, 5, false)
        assertEquals(10, body.getInt("page"))
        assertFalse(body.has("finished"))
        assertFalse(body.has("rewind"))
    }

    @Test
    fun the_last_page_says_finished() {
        assertTrue(ReaderModel.record(39, 40, 5, false).getBoolean("finished"))
    }

    @Test
    fun a_page_below_the_one_held_says_rewind_and_not_finished() {
        val body = ReaderModel.record(40 - 1 - 20, 40, 39, false)
        assertTrue(body.getBoolean("rewind"))
        assertFalse(body.getBoolean("finished"))
    }

    @Test
    fun the_first_write_of_a_finished_volume_read_again_says_rewind_even_at_the_held_page() {
        assertTrue(ReaderModel.record(0, 40, 0, true).getBoolean("rewind"))
    }
}
