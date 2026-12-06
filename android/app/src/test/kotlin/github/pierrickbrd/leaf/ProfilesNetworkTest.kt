package github.pierrickbrd.leaf

import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test

/** Making a profile and changing to one, one request at a time: each way the server refuses is its own answer. */
class ProfilesNetworkTest {
    @get:Rule val french = French()

    private val draft = Draft("Camille", "prune")

    private fun created(status: Int, body: String): Created = LocalServer().use { server ->
        server.says(status, body)
        Profiles.create(Api(FixedWire(server.address)), draft)
    }

    @Test fun a_profile_refused_is_refused_for_the_reason_the_server_gives() {
        assertEquals(Created.NameTaken, created(409, """{"error":"name taken"}"""))
        assertEquals(Created.ColorTaken, created(409, """{"error":"colour taken"}"""))
        assertEquals(Created.BadName, created(400, """{"error":"a name cannot be empty"}"""))
        assertEquals(Created.BadCode, created(400, """{"error":"the code is 4 to 8 characters"}"""))
        assertEquals(Created.CodesDiffer, created(400, """{"error":"the code is typed twice"}"""))
        assertEquals(Created.CodesDiffer, created(400, """{"error":"the two codes differ"}"""))
        assertEquals(Created.WrongPrincipalCode, created(403, """{"error":"code"}"""))
        assertTrue(created(403, """{"error":"something else"}""") is Created.Failed)
        assertTrue(created(400, """{"error":"something nobody taught"}""") is Created.Failed)
        assertTrue(created(201, "not json") is Created.Failed)
        assertEquals(Created.TooManyCodes(7), LocalServer().use { server ->
            server.says(429, "", mapOf("Retry-After" to "7"))
            Profiles.create(Api(FixedWire(server.address)), draft)
        })
    }

    private fun switched(status: Int, body: String): Switched = LocalServer().use { server ->
        server.says(status, body)
        Profiles.switch(Api(FixedWire(server.address)), "a", "1234", true)
    }

    @Test fun a_change_of_profile_is_refused_for_a_wrong_code_too_many_tries_or_a_broken_answer() {
        assertEquals(Switched.WrongCode, switched(403, """{"error":"code"}"""))
        assertTrue(switched(403, """{"error":"other"}""") is Switched.Failed)
        assertTrue(switched(200, "not json") is Switched.Failed)
        assertTrue(switched(500, "") is Switched.Failed)
        assertEquals(Switched.TooManyCodes(3), LocalServer().use { server ->
            server.says(429, "", mapOf("Retry-After" to "3"))
            Profiles.switch(Api(FixedWire(server.address)), "a", "1234", true)
        })
    }
}
