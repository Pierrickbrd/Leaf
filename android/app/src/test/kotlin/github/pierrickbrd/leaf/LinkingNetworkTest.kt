package github.pierrickbrd.leaf

import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test

/** The two calls made before a device is linked, against a server of the machine's own. */
class LinkingNetworkTest {
    @get:Rule val french = French()

    @Test fun a_code_exchanged_gives_the_key_and_says_this_device_is_a_phone() {
        LocalServer().use { server ->
            server.says(201, """{"key":"k-1","device":{"name":"Liseuse"}}""")
            val done = Linking.request(linkTo(server.address), "Liseuse")
            assertEquals(Linked.Done("k-1", "Liseuse"), done)
            val sent = server.heard.single()
            assertEquals("POST", sent.method)
            assertEquals("/link", sent.path)
            assertTrue(sent.body.contains(""""code":"ABCDEFGH""""))
            assertTrue(sent.body.contains(""""kind":"phone""""))
        }
    }

    @Test fun what_the_server_refuses_is_said_as_each_refusal() {
        LocalServer().use { server ->
            server.says(409, """{"name":"Liseuse"}""")
            assertEquals(Linked.NameTaken("Liseuse"), Linking.request(linkTo(server.address), "Liseuse"))
            server.says(410, "{}")
            assertEquals(Linked.NoLongerValid, Linking.request(linkTo(server.address), "x"))
            server.says(429, "{}", mapOf("Retry-After" to "30"))
            assertEquals(Linked.TooManyTries(30), Linking.request(linkTo(server.address), "x"))
            server.says(400, "{}")
            assertEquals(Linked.NameNotAccepted, Linking.request(linkTo(server.address), "x"))
        }
    }

    @Test fun an_answer_that_is_not_a_leaf_one_is_nobody() {
        assertEquals(Linked.NobodyAnswers, Linking.answer(201, "not json", null))
        assertEquals(Linked.NobodyAnswers, Linking.answer(500, "{}", null))
        assertEquals(Linked.TooManyTries(null), Linking.answer(429, "{}", null))
        assertEquals(Linked.TooManyTries(null), Linking.answer(429, "{}", "soon"))
    }

    @Test fun nobody_at_the_address_and_a_certificate_that_is_not_the_one_are_told_apart() {
        val port = LocalServer().use { it.port }
        assertEquals(Linked.NobodyAnswers, Linking.request(linkTo("http://127.0.0.1:$port"), "x"))
        LocalServer().use { server ->
            val https = "https://127.0.0.1:${server.port}"
            assertEquals(Linked.WrongCertificate, Linking.request(linkTo(https, "ab".repeat(32)), "x"))
            assertEquals(Linked.NobodyAnswers, Linking.request(linkTo(https), "x"))
        }
    }

    @Test fun a_library_is_looked_at_before_a_code_is_spent() {
        LocalServer().use { server ->
            server.says(200, """{"status":"ok","library":42}""")
            assertEquals(Looked.Found(42), Looking.look(linkTo(server.address)))
            assertEquals("/health", server.heard.single().path)
            server.says(503, "{}")
            assertEquals(Looked.NobodyAnswers, Looking.look(linkTo(server.address)))
            val https = "https://127.0.0.1:${server.port}"
            assertEquals(Looked.WrongCertificate, Looking.look(linkTo(https, "ab".repeat(32))))
            assertEquals(Looked.NobodyAnswers, Looking.look(linkTo(https)))
        }
        val port = LocalServer().use { it.port }
        assertEquals(Looked.NobodyAnswers, Looking.look(linkTo("http://127.0.0.1:$port")))
    }

    @Test fun what_health_says_is_read_and_anything_else_is_nobody() {
        assertEquals(Looked.Found(3), Looking.answer("""{"status":"ok","library":3}"""))
        assertEquals(Looked.NobodyAnswers, Looking.answer("""{"status":"down","library":3}"""))
        assertEquals(Looked.NobodyAnswers, Looking.answer("""{"status":"ok"}"""))
        assertEquals(Looked.NobodyAnswers, Looking.answer("nothing"))
    }

    @Test fun an_address_that_is_no_address_is_nobody_for_both_calls() {
        val broken = linkTo("http://127.0.0.1:1").copy(address = "http://bad host")
        assertEquals(Linked.NobodyAnswers, Linking.request(broken, "x"))
        assertEquals(Looked.NobodyAnswers, Looking.look(broken))
    }
}
