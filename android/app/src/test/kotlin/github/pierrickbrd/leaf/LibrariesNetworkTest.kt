package github.pierrickbrd.leaf

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test
import kotlinx.coroutines.cancelAndJoin
import kotlinx.coroutines.launch

/** The personal library as the phone asks for it, one request at a time, against a server of the machine's own. */
class LibrariesNetworkTest {
    @get:Rule val french = French()

    private val listing = """{"libraries":[{"id":"common","kind":"common","state":"open"},{"id":"personal:p1","kind":"personal","state":"locked","color":"prune"}]}"""

    @Test fun the_list_is_read_and_the_personal_library_is_the_one_that_is_picked() {
        val all = Libraries.parse(listing)!!
        assertEquals(2, all.size)
        assertEquals(Library("personal:p1", true, LibraryState.Locked, "prune"), all[1])
        assertNull(all[0].color)
        assertNull(Libraries.parse("not json"))
        assertEquals(LibraryState.Locked, LibraryState.of("anything else"))
        for ((word, state) in listOf("open" to LibraryState.Open, "opening" to LibraryState.Opening, "absent" to LibraryState.Absent, "suspended" to LibraryState.Suspended))
            assertEquals(state, LibraryState.of(word))
        LocalServer().use { server ->
            server.says(200, listing)
            assertEquals("personal:p1", Libraries.personal(Api(FixedWire(server.address)))!!.id)
            server.says(500)
            assertNull(Libraries.personal(Api(FixedWire(server.address))))
            server.says(200, "{}")
            assertNull(Libraries.personal(Api(FixedWire(server.address))))
        }
        val port = LocalServer().use { it.port }
        assertNull(Libraries.personal(Api(FixedWire("http://127.0.0.1:$port"))))
    }

    @Test fun a_library_closed_behind_the_phone_is_one_that_it_is_inside_of_and_the_list_says_locked() {
        val locked = Library("personal:p1", true, LibraryState.Locked, null)
        assertTrue(Libraries.closedBehindUs(true, locked))
        assertFalse(Libraries.closedBehindUs(false, locked))
        assertFalse(Libraries.closedBehindUs(true, locked.copy(state = LibraryState.Open)))
        assertFalse(Libraries.closedBehindUs(true, null))
    }

    @Test fun making_one_gives_the_recovery_key_and_each_refusal_is_its_own_answer() {
        LocalServer().use { server ->
            val api = Api(FixedWire(server.address))
            server.says(201, """{"recoveryKey":"AAAA-BBBB"}""")
            assertEquals(Entered.Made("AAAA-BBBB"), Libraries.create(api, "secret", "prune"))
            assertEquals("POST", server.heard.last().method)
            assertTrue(server.heard.last().body.contains(""""color":"prune""""))
            server.says(201, "not json")
            assertEquals(Entered.Done, Libraries.create(api, "secret", "prune"))
            server.says(401)
            assertEquals(Entered.WrongSecret, Libraries.create(api, "secret", "prune"))
            server.says(429, "{}", mapOf("Retry-After" to "9"))
            assertEquals(Entered.TooMany(9), Libraries.create(api, "secret", "prune"))
            server.says(400)
            assertEquals(Entered.TooShort, Libraries.create(api, "x", "prune"))
            server.says(500)
            assertTrue(Libraries.create(api, "secret", "prune") is Entered.Failed)
        }
        val port = LocalServer().use { it.port }
        assertEquals(Entered.Failed(Reply.NobodyAnswers), Libraries.create(Api(FixedWire("http://127.0.0.1:$port")), "secret", "prune"))
    }

    @Test fun a_refusal_of_a_colour_or_a_key_is_not_said_to_be_a_password_too_short() {
        // Every 400 was read as « password too short », so the colour sheet said it of a colour (7 December 2026).
        LocalServer().use { server ->
            val api = Api(FixedWire(server.address))
            server.says(400)
            assertTrue(Libraries.chooseColor(api, "nope") is Entered.Failed)
            assertTrue(Libraries.recover(api, "not a key", "password") is Entered.Failed)
            assertEquals(Entered.TooShort, Libraries.changePassword(api, "old", "x"))
            assertEquals(Entered.TooShort, Libraries.unlock(api, "x") {})
        }
    }

    @Test fun a_colour_the_server_says_is_null_is_none_and_not_the_word_null() {
        assertNull(Libraries.parse("""{"libraries":[{"id":"personal:p1","kind":"personal","state":"open","color":null}]}""")!![0].color)
    }

    @Test fun the_other_routes_say_what_they_ask_and_what_they_receive() {
        LocalServer().use { server ->
            val api = Api(FixedWire(server.address))
            server.says(204)
            assertEquals(Entered.Done, Libraries.lock(api))
            assertEquals("/libraries/personal/lock", server.heard.last().path)
            assertEquals(Entered.Done, Libraries.changePassword(api, "old", "new"))
            assertEquals("PUT", server.heard.last().method)
            assertEquals(Entered.Done, Libraries.chooseColor(api, "corail"))
            assertEquals("/libraries/personal/color", server.heard.last().path)
            assertEquals(Entered.Done, Libraries.delete(api, "p 1"))
            // The id is encoded on the way out, and the server decodes it back.
            assertEquals("/libraries/personal/p+1", server.heard.last().path.replace(" ", "+"))
            server.says(200, """{"recoveryKey":"CCCC-DDDD"}""")
            assertEquals(Entered.Made("CCCC-DDDD"), Libraries.recover(api, "AAAA-BBBB", "new"))
            assertEquals("/libraries/personal/recover", server.heard.last().path)
        }
    }

    @Test fun an_unlock_that_is_answered_at_once_is_not_waited_for() {
        LocalServer().use { server ->
            val api = Api(FixedWire(server.address))
            val pauses = mutableListOf<Long>()
            server.says(204)
            assertEquals(Entered.Done, Libraries.unlock(api, "secret") { pauses += it })
            server.says(401)
            assertEquals(Entered.WrongSecret, Libraries.unlock(api, "bad") { pauses += it })
            assertTrue(pauses.isEmpty())
        }
    }

    @Test fun an_unlock_that_the_opening_outlasts_asks_the_list_until_it_says_open_or_gives_up() {
        assertTrue(Libraries.stillOpening(Reply.NobodyAnswers))
        assertTrue(Libraries.stillOpening(Reply.Answered(202, "", null)))
        assertFalse(Libraries.stillOpening(Reply.Answered(204, "", null)))
        LocalServer().use { server ->
            val api = Api(FixedWire(server.address))
            val pauses = mutableListOf<Long>()
            var asks = 0
            server.answer = { exchange ->
                if (exchange.requestURI.path.endsWith("/unlock")) server.send(exchange, 202)
                else server.send(exchange, 200, listing.replace(""""state":"locked"""", if (++asks < 3) """"state":"opening"""" else """"state":"open""""))
            }
            assertEquals(Entered.Done, Libraries.unlock(api, "secret") { pauses += it })
            assertEquals(listOf(3000L, 3000L, 3000L), pauses)

            // Locked again: it could not be built, and waiting longer will not change that.
            server.answer = { exchange ->
                if (exchange.requestURI.path.endsWith("/unlock")) server.send(exchange, 202)
                else server.send(exchange, 200, listing)
            }
            pauses.clear()
            assertTrue(Libraries.unlock(api, "secret") { pauses += it } is Entered.Failed)
            assertEquals(1, pauses.size)

            // Never answered: ten minutes of asking, then it is given up.
            server.answer = { exchange ->
                if (exchange.requestURI.path.endsWith("/unlock")) server.send(exchange, 202)
                else server.send(exchange, 200, listing.replace(""""state":"locked"""", """"state":"opening""""))
            }
            pauses.clear()
            assertTrue(Libraries.unlock(api, "secret") { pauses += it } is Entered.Failed)
            assertEquals(200, pauses.size)
        }
    }

    @Test fun a_sheet_closed_while_a_library_opens_stops_the_waiting() {
        // The wait sleeps three seconds between its questions; cancelled, it must end at once and not at the tenth minute.
        LocalServer().use { server ->
            server.says(202)
            val api = Api(FixedWire(server.address))
            kotlinx.coroutines.runBlocking {
                val waiting = launch { Libraries.blocking { Libraries.unlock(api, "secret") } }
                while (server.heard.isEmpty()) kotlinx.coroutines.delay(10)
                val ended = kotlinx.coroutines.withTimeoutOrNull(2_000) { waiting.cancelAndJoin(); true }
                assertEquals(true, ended)
            }
        }
    }
}
