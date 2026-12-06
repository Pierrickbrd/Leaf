package github.pierrickbrd.leaf

import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.runBlocking
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class LiveTest {
    @get:org.junit.Rule val french = French()
    private fun body(vararg counters: Long): String {
        val all = Domain.entries.indices.map { counters.getOrElse(it) { 0 } }
        val c = Domain.entries.mapIndexed { i, d -> "\"${d.word}\":${all[i]}" }.joinToString(",")
        // As the server writes it: always the six counters, in the order of the domains.
        return """{"token":"${all.joinToString(".")}","counters":{$c}}"""
    }

    private fun answered(status: Int, text: String = "", retryAfter: Int? = null) = Reply.Answered(status, text, retryAfter)

    /** Replies in turn; when they are used up the loop is cancelled, which is how a test ends it. */
    private class Script(private val replies: List<Reply>) {
        var next = 0
        val asked = mutableListOf<Pair<String?, Int>>()
        val slept = mutableListOf<Long>()
        suspend fun ask(since: String?, wait: Int): Reply {
            asked += since to wait
            if (next >= replies.size) throw CancellationException("done")
            return replies[next++]
        }
        suspend fun sleep(ms: Long) { slept += ms }
    }

    private class Heard : Live.Listener {
        val live = mutableListOf<Boolean>()
        val moved = mutableListOf<Set<Domain>>()
        var shut = 0
        var choose = 0
        override fun live(on: Boolean) { live += on }
        override fun moved(domains: Set<Domain>) { moved += domains }
        override fun shut() { shut++ }
        override fun mustChoose() { choose++ }
    }

    private fun run(vararg replies: Reply): Triple<Script, Heard, Live> {
        val script = Script(replies.toList())
        val heard = Heard()
        val live = Live(script::ask, script::sleep)
        try { runBlocking { live.run(heard) } } catch (_: CancellationException) {}
        return Triple(script, heard, live)
    }

    @Test
    fun an_answer_is_read_into_a_token_and_six_counters() {
        val said = LiveModel.parse(body(4, 3, 2, 1, 0, 9))!!
        assertEquals("4.3.2.1.0.9", said.token)
        assertEquals(9L, said.counters[Domain.Scan])
        assertEquals(4L, said.counters[Domain.Catalogue])
    }

    @Test
    fun an_answer_missing_a_counter_is_refused() {
        assertNull(LiveModel.parse("""{"token":"1","counters":{"catalogue":1}}"""))
        assertNull(LiveModel.parse("not json"))
    }

    @Test
    fun the_first_answer_is_where_things_stand_and_moves_nothing() {
        val (script, heard) = run(answered(200, body(9, 3)))
        assertTrue(heard.moved.isEmpty())
        assertEquals(listOf(true), heard.live)
        // No token to hand back yet, then the one the server gave.
        assertNull(script.asked[0].first)
        assertEquals("9.3.0.0.0.0", script.asked[1].first)
        assertEquals(Live.HOLD_S, script.asked[1].second)
    }

    @Test
    fun only_the_domain_that_moved_is_said() {
        val (_, heard) = run(answered(200, body(1, 0)), answered(200, body(1, 1)), answered(200, body(1, 1, 0, 2, 0, 5)))
        assertEquals(listOf(setOf(Domain.Progress), setOf(Domain.Devices, Domain.Scan)), heard.moved)
    }

    @Test
    fun a_question_answered_with_nothing_new_says_nothing() {
        val (_, heard) = run(answered(200, body(1)), answered(200, body(1)), answered(200, body(1)))
        assertTrue(heard.moved.isEmpty())
    }

    @Test
    fun a_counter_that_went_down_is_a_server_that_started_over_and_everything_moved() {
        val (_, heard) = run(answered(200, body(7, 7, 7, 7, 7, 7)), answered(200, body(7, 7, 7, 7, 7, 0)))
        assertEquals(listOf(Domain.entries.toSet()), heard.moved)
    }

    @Test
    fun an_older_server_is_not_live_and_is_asked_again_in_five_minutes() {
        val (script, heard) = run(answered(404, """{"error":"nope"}"""))
        assertEquals(listOf(false), heard.live)
        assertEquals(listOf(Live.UNKNOWN_MS), script.slept)
    }

    @Test
    fun a_failure_waits_longer_each_time_up_to_a_ceiling_and_a_success_starts_over() {
        val (script, heard) = run(
            Reply.NobodyAnswers, Reply.NobodyAnswers, Reply.NobodyAnswers, Reply.NobodyAnswers,
            Reply.NobodyAnswers, Reply.NobodyAnswers, Reply.NobodyAnswers,
            answered(200, body(1)), Reply.NobodyAnswers,
        )
        assertEquals(listOf(2_000L, 4_000L, 8_000L, 16_000L, 30_000L, 30_000L, 30_000L, 2_000L), script.slept)
        assertFalse(heard.live.first())
    }

    @Test
    fun a_failure_keeps_the_token_so_that_what_moved_meanwhile_is_said_on_return() {
        val (script, heard) = run(answered(200, body(1)), Reply.NobodyAnswers, answered(200, body(2)))
        assertEquals("1.0.0.0.0.0", script.asked[2].first)
        assertEquals(listOf(setOf(Domain.Catalogue)), heard.moved)
    }

    @Test
    fun a_broken_answer_is_a_failure_and_not_a_change() {
        val (script, heard) = run(answered(200, """{"token":"x"}"""))
        assertTrue(heard.moved.isEmpty())
        assertEquals(listOf(false), heard.live)
        assertEquals(listOf(2_000L), script.slept)
    }

    @Test
    fun a_shut_library_is_said_and_a_choice_owed_is_said() {
        val (_, heard) = run(answered(423, """{"error":"locked"}"""), answered(409, """{"error":"choose a profile"}"""))
        assertEquals(1, heard.shut)
        assertEquals(1, heard.choose)
    }

    @Test
    fun a_server_that_says_how_long_to_wait_is_waited_for() {
        val (script, _) = run(answered(503, "", retryAfter = 12))
        assertEquals(listOf(12_000L), script.slept)
    }

    @Test
    fun a_refused_key_stops_the_loop_for_good() {
        val (script, heard) = run(answered(403, """{"error":"unknown key"}"""), answered(200, body(1)))
        assertEquals(1, script.asked.size)
        assertEquals(listOf(false), heard.live)
    }

    @Test
    fun starting_over_forgets_the_token() {
        val script = Script(listOf(answered(200, body(1)), answered(200, body(2))))
        val live = Live(script::ask, script::sleep)
        try { runBlocking { live.run(Heard()) } } catch (_: CancellationException) {}
        live.startOver()
        val second = Script(listOf(answered(200, body(5))))
        val again = Live(second::ask, second::sleep)
        try { runBlocking { again.run(Heard()) } } catch (_: CancellationException) {}
        assertNull(second.asked[0].first)
    }

    @Test
    fun the_question_carries_the_token_and_the_wait_only_when_there_is_a_token() {
        assertEquals("/changes", Live.path(null, 25))
        assertEquals("/changes?since=4.3.2.1.0.9&wait=25", Live.path("4.3.2.1.0.9", 25))
    }

    @Test
    fun only_an_unknown_key_is_the_refusal_that_unlinks() {
        assertTrue(Api.unknownKey("""{"error":"unknown key"}"""))
        assertFalse(Api.unknownKey("""{"error":"this key may not import"}"""))
        assertFalse(Api.unknownKey("not json"))
    }

    @Test
    fun a_server_of_another_api_is_told_by_its_number_and_an_unlinked_device_by_a_sentence() {
        assertTrue(Words.otherApi(2).contains("(2)"))
        assertTrue(Words.DEVICE_UNLINKED.isNotBlank())
    }

    @Test
    fun only_a_write_the_server_took_is_announced() {
        assertTrue(answered(204).landed)
        assertFalse(answered(409).landed)
        assertFalse(answered(503, retryAfter = 2).landed)
        assertFalse(Reply.NobodyAnswers.landed)
        assertFalse(Reply.OtherApi(2).landed)
    }
}
