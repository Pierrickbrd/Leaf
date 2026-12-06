package github.pierrickbrd.leaf

import kotlinx.coroutines.flow.launchIn
import kotlinx.coroutines.flow.onEach
import kotlinx.coroutines.runBlocking
import org.junit.Assert.assertEquals
import org.junit.Test

/** What an action or the server says moved, and which counter each word moves. */
class ChangesTest {
    private data class Counters(val tick: Int, val reading: Int, val devices: Int, val scans: Int)

    private fun now() = Counters(Changes.tick, Changes.reading, Changes.devices, Changes.scans)

    @Test fun each_domain_moves_only_its_own_counter() {
        val before = now()
        Changes.said(setOf(Domain.Catalogue))
        assertEquals(before.copy(tick = before.tick + 1), now())
        Changes.said(setOf(Domain.Progress))
        assertEquals(before.copy(tick = before.tick + 1, reading = before.reading + 1), now())
        Changes.said(setOf(Domain.Devices))
        Changes.said(setOf(Domain.Scan))
        assertEquals(Counters(before.tick + 1, before.reading + 1, before.devices + 1, before.scans + 1), now())
    }

    @Test fun a_domain_the_lists_do_not_draw_from_moves_nothing() {
        val before = now()
        Changes.said(setOf(Domain.Libraries))
        Changes.said(emptySet())
        assertEquals(before, now())
    }

    @Test fun the_direct_calls_move_the_counters_they_name() {
        val tick = Changes.tick
        val reading = Changes.reading
        val profiles = Changes.profiles
        Changes.happened()
        Changes.readingMoved()
        Changes.profileMoved()
        assertEquals(tick + 1, Changes.tick)
        assertEquals(reading + 1, Changes.reading)
        assertEquals(profiles + 1, Changes.profiles)
    }

    @Test fun a_series_named_is_heard_by_whoever_listens() = runBlocking {
        val heard = mutableListOf<String>()
        val job = Changes.series.onEach { heard += it }.launchIn(kotlinx.coroutines.CoroutineScope(kotlinx.coroutines.Dispatchers.Unconfined))
        Changes.touched("s1")
        Changes.touched("s2")
        job.cancel()
        assertEquals(listOf("s1", "s2"), heard)
    }
}
