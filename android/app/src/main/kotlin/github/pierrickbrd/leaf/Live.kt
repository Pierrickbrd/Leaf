package github.pierrickbrd.leaf

import kotlinx.coroutines.currentCoroutineContext
import kotlinx.coroutines.delay
import kotlinx.coroutines.isActive
import org.json.JSONException
import org.json.JSONObject

/** A kind of thing the server counts changes of (`GET /changes`). */
enum class Domain(val word: String) {
    Catalogue("catalogue"), Progress("progress"), Profiles("profiles"),
    Devices("devices"), Libraries("libraries"), Scan("scan"),
}

/** Where the server said things stand: an opaque token to hand back, and a counter per domain. */
data class Standing(val token: String, val counters: Map<Domain, Long>)

/** What the server says has changed, read without being loaded: counters, never contents. */
object LiveModel {
    fun parse(body: String): Standing? = try {
        val said = JSONObject(body)
        val counters = said.getJSONObject("counters")
        Standing(said.getString("token"), Domain.entries.associateWith { counters.getLong(it.word) })
    } catch (_: JSONException) {
        null
    }

    /**
     * Which domains moved between two answers. The first answer is where things stand, not something that
     * happened: nothing moved. A counter that went down is a server that started over, and then nothing held
     * before is to be trusted, a domain whose counter happens to read the same included.
     */
    fun moved(before: Standing?, now: Standing): Set<Domain> {
        if (before == null || before.token == now.token) return emptySet()
        val startedOver = Domain.entries.any { now.counters.getValue(it) < before.counters.getValue(it) }
        return Domain.entries.filter { startedOver || now.counters[it] != before.counters[it] }.toSet()
    }
}

/**
 * The question held open: `GET /changes` comes back when a counter moved, or after [HOLD_S] seconds with nothing to
 * say, and is asked again at once. Nothing is loaded here: it says *which* domain moved, and whoever shows that
 * domain loads it the way it did the first time, so a value has one way onto a screen and not two.
 *
 * What it keeps across [run]s is where things stood, so that what moved while the application was out of sight is
 * said as soon as it is back in front.
 */
class Live(
    /** One question: what the last answer's token was (or nothing), and how long the server may hold it. */
    private val ask: suspend (since: String?, waitSeconds: Int) -> Reply,
    private val sleep: suspend (Long) -> Unit = { delay(it) },
) {
    interface Listener {
        /** Whether the server answers the question and the loop is turning. */
        fun live(on: Boolean)
        fun moved(domains: Set<Domain>)
        /** The library asked about is shut (423): the server closed it, or it has not opened. */
        fun shut() { /* Not every listener cares that a library was shut. */ }
        /** The server refuses to answer until a profile is chosen (409). */
        fun mustChoose() { /* Not every listener is asked to choose a profile. */ }
    }

    private var last: Standing? = null

    /** Forgets where things stood: another library is on screen, or another profile reads. */
    fun startOver() { last = null }

    /** Asks until cancelled, or until the key is refused for good. */
    suspend fun run(listener: Listener) {
        var pause = 0L
        while (currentCoroutineContext().isActive) {
            val reply = ask(last?.token, HOLD_S)
            when {
                reply is Reply.Answered && reply.status == 200 -> pause = answered(reply.body, listener, pause)
                // An older server does not know the route: nothing to wait for, and the screens that asked on a
                // timer go on doing so. Asked again in a while, in case it was updated.
                reply is Reply.Answered && reply.status == 404 -> {
                    listener.live(false)
                    sleep(UNKNOWN_MS)
                }
                // The key is not known: this device was taken off the library, and asking again would only be
                // counted against it. `Api.keyUnknown` has told the screen.
                reply is Reply.Answered && reply.status == 403 -> {
                    listener.live(false)
                    return
                }
                else -> pause = refused(reply, listener, pause)
            }
        }
    }

    /** What the server said to the question, read: the pause to start from next time, which is none when it made sense. */
    private suspend fun answered(body: String, listener: Listener, pause: Long): Long {
        val now = LiveModel.parse(body)
        if (now == null) {
            listener.live(false)
            return next(pause).also { sleep(it) }
        }
        listener.live(true)
        val moved = LiveModel.moved(last, now)
        last = now
        if (moved.isNotEmpty()) listener.moved(moved)
        return 0
    }

    /** Anything else: said to the listener when it is about it, then waited for longer each time, or as long as the server asked. */
    private suspend fun refused(reply: Reply, listener: Listener, pause: Long): Long {
        listener.live(false)
        val status = (reply as? Reply.Answered)?.status
        if (status == 423) listener.shut()
        if (status == 409) listener.mustChoose()
        val longer = next(pause)
        val said = ((reply as? Reply.Answered)?.retryAfter ?: 0) * 1000L
        sleep(maxOf(longer, minOf(said, LONGEST_PAUSE_MS)))
        return longer
    }

    private fun next(pause: Long) = if (pause == 0L) FIRST_PAUSE_MS else minOf(pause * 2, LONGEST_PAUSE_MS)

    companion object {
        /** The longest the server may hold a question, in seconds: under what a mobile network leaves silent. */
        const val HOLD_S = 25
        /** How long a request may stay silent before it is given up: the hold, and room for the network. */
        const val PATIENCE_MS = (HOLD_S + 15) * 1000
        const val FIRST_PAUSE_MS = 2_000L
        const val LONGEST_PAUSE_MS = 30_000L
        const val UNKNOWN_MS = 5 * 60 * 1000L

        /** The question as the API is called: `GET /changes`, with the token and the wait when there is one. */
        fun path(since: String?, wait: Int) =
            if (since == null) "/changes" else "/changes?since=" + java.net.URLEncoder.encode(since, "UTF-8") + "&wait=" + wait
    }
}
