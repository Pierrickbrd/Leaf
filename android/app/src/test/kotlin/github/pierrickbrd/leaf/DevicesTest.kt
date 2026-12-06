package github.pierrickbrd.leaf

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test

/** The devices of the library, as the phone asks for them: the list, its own name, the codes that link another. */
class DevicesTest {
    @get:Rule val french = French()

    private val code = """{"id":"c1","code":"ABCDEFGH","link":"leaf://h/lier/ABCDEFGH","expiresAt":1790000000,"localNetwork":true}"""

    @Test fun the_list_is_read_with_the_time_a_device_was_last_seen_when_it_was() {
        val all = Devices.parseList("""{"devices":[{"id":"d1","name":"Liseuse","seenAt":5,"profile":"Camille","kept":true,"here":true},{"id":"d2","name":"Portable","seenAt":null}]}""")!!
        assertEquals(DeviceEntry("d1", "Liseuse", 5L, "Camille", true, true), all[0])
        assertNull(all[1].seenAt)
        assertNull(Devices.parseList("x"))
        assertEquals("Camille", Devices.nameSent("  Camille "))
        assertNull(Devices.nameSent("   "))
    }

    @Test fun a_code_made_and_what_becomes_of_it_are_read() {
        assertEquals(IssuedCode("c1", "ABCDEFGH", "leaf://h/lier/ABCDEFGH", 1790000000L, true), Devices.parseIssued(code))
        assertNull(Devices.parseIssued("{}"))
        assertEquals(Followed.Served("Tablette"), Devices.parseFollowed("""{"state":"served","name":"Tablette"}"""))
        assertEquals(Followed.Served(null), Devices.parseFollowed("""{"state":"served","name":null}"""))
        assertEquals(Followed.Served(null), Devices.parseFollowed("""{"state":"served","name":" "}"""))
        assertEquals(Followed.Waiting, Devices.parseFollowed("""{"state":"waiting"}"""))
        assertNull(Devices.parseFollowed("x"))
    }

    @Test fun the_list_is_asked_and_a_refusal_is_no_list() {
        LocalServer().use { server ->
            val api = Api(FixedWire(server.address))
            server.says(200, """{"devices":[{"id":"d1","name":"L"}]}""")
            assertEquals(1, Devices.list(api)!!.size)
            server.says(403)
            assertNull(Devices.list(api))
        }
        val port = LocalServer().use { it.port }
        assertNull(Devices.list(Api(FixedWire("http://127.0.0.1:$port"))))
    }

    @Test fun a_rename_is_each_of_its_answers() {
        LocalServer().use { server ->
            val api = Api(FixedWire(server.address))
            assertEquals(Renamed.Invalid, Devices.rename(api, "  "))
            assertTrue(server.heard.isEmpty())
            server.says(200, """{"name":"Liseuse 2"}""")
            assertEquals(Renamed.Done("Liseuse 2"), Devices.rename(api, " Liseuse 2 "))
            server.says(200, "no json")
            assertEquals(Renamed.Done("Liseuse"), Devices.rename(api, " Liseuse "))
            server.says(400)
            assertEquals(Renamed.Invalid, Devices.rename(api, "x"))
            server.says(403)
            assertEquals(Renamed.Refused, Devices.rename(api, "x"))
            server.says(409, """{"error":"name","name":"Portable"}""")
            assertEquals(Renamed.Taken("Portable"), Devices.rename(api, "portable"))
            server.says(409, """{"error":"other"}""")
            assertEquals(Renamed.Refused, Devices.rename(api, "x"))
            server.says(409, "no json")
            assertEquals(Renamed.Refused, Devices.rename(api, "x"))
            server.says(500)
            assertTrue(Devices.rename(api, "x") is Renamed.Failed)
        }
        val port = LocalServer().use { it.port }
        assertTrue(Devices.rename(Api(FixedWire("http://127.0.0.1:$port")), "x") is Renamed.Failed)
    }

    @Test fun a_code_is_asked_for_and_each_refusal_is_its_own() {
        LocalServer().use { server ->
            val api = Api(FixedWire(server.address))
            server.says(201, code)
            assertTrue(Devices.issue(api) is Issued.Made)
            server.says(201, "no json")
            assertTrue(Devices.issue(api) is Issued.Failed)
            server.says(409, """{"error":"unreachable"}""")
            assertEquals(Issued.OnlyHere, Devices.issue(api))
            server.says(409, """{"error":"other"}""")
            assertEquals(Issued.Refused, Devices.issue(api))
            server.says(409, "no json")
            assertEquals(Issued.Refused, Devices.issue(api))
            server.says(403)
            assertEquals(Issued.Refused, Devices.issue(api))
            server.says(500)
            assertTrue(Devices.issue(api) is Issued.Failed)
        }
        val port = LocalServer().use { it.port }
        assertTrue(Devices.issue(Api(FixedWire("http://127.0.0.1:$port"))) is Issued.Failed)
    }

    @Test fun a_code_is_followed_until_it_is_used_or_gone_and_can_be_withdrawn() {
        LocalServer().use { server ->
            val api = Api(FixedWire(server.address))
            server.says(200, """{"state":"served","name":"Tablette"}""")
            assertEquals(Followed.Served("Tablette"), Devices.follow(api, "c 1"))
            server.says(200, "no json")
            assertEquals(Followed.Waiting, Devices.follow(api, "c1"))
            server.says(404)
            assertEquals(Followed.Gone, Devices.follow(api, "c1"))
            server.says(500)
            assertEquals(Followed.Waiting, Devices.follow(api, "c1"))
            server.says(204)
            Devices.withdraw(api, "c1")
            assertEquals("DELETE", server.heard.last().method)
            assertEquals("/link/codes/c1", server.heard.last().path)
        }
        val port = LocalServer().use { it.port }
        assertEquals(Followed.Waiting, Devices.follow(Api(FixedWire("http://127.0.0.1:$port")), "c1"))
    }
}
