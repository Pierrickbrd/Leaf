package github.pierrickbrd.leaf

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Test
import java.io.File

/** The cases of `desktop/tests/reads_a_link.cpp`: both clients read a link the same way. */
class LinkTest {
    private val print = "0123456789abcdef".repeat(4)

    @Test
    fun a_link_reads_into_an_address_a_code_and_a_fingerprint() {
        val cases = listOf(
            Triple("leaf://192.168.1.20:8081/lier/ABCDEFGH?empreinte=$print", "https://192.168.1.20:8081", print),
            Triple("leaf://leaf.example.net:9000/lier/ABCDEFGH", "https://leaf.example.net:9000", ""),
            Triple("leaf://h/lier/ABCDEFGH?empreinte=${print.uppercase()}", "https://h", print),
            Triple("leaf://h/lier/ABCDEFGH?autre=1&empreinte=$print", "https://h", print),
        )
        for ((typed, address, fingerprint) in cases) {
            val link = Link.read(typed)
            assertNotNull(typed, link)
            assertEquals(typed, address, link!!.address)
            assertEquals(typed, "ABCDEFGH", link.code)
            assertEquals(typed, fingerprint, link.fingerprint)
        }
    }

    @Test
    fun no_port_means_443() {
        val link = Link.read("leaf://leaf.example.net/lier/ABCDEFGH")!!
        assertEquals("https://leaf.example.net", link.address)
        assertEquals(443, link.port)
        assertEquals(link.address, Link.read("leaf://leaf.example.net:443/lier/ABCDEFGH")!!.address)
    }

    @Test
    fun the_loopback_is_read_as_plain_http() {
        assertEquals("http://127.0.0.1:8081", Link.read("leaf://127.0.0.1:8081/lier/ABCDEFGH")!!.address)
        assertEquals("http://localhost:8081", Link.read("leaf://localhost:8081/lier/ABCDEFGH")!!.address)
        // Not in the network security file, so not plain: the platform would refuse it when the connection is made.
        assertEquals("https://[::1]:8081", Link.read("leaf://[::1]:8081/lier/ABCDEFGH")!!.address)
    }

    @Test
    fun spaces_newlines_case_and_a_trailing_slash_are_forgiven() {
        for (typed in listOf(
            "  leaf://h/lier/abcd-efgh/\n",
            "\tLEAF://H/lier/ABCD-EFGH\r\n",
            "leaf://h/lier/ABCD\n-EFGH",
            "leaf://h/lier/AbCdEfGh/",
        )) {
            val link = Link.read(typed)
            assertNotNull(typed, link)
            assertEquals("https://h", link!!.address)
            assertEquals("ABCDEFGH", link.code)
        }
    }

    @Test
    fun an_ipv6_address_keeps_its_brackets() {
        val link = Link.read("leaf://[fe80::1]:8081/lier/ABCDEFGH")!!
        assertEquals("https://[fe80::1]:8081", link.address)
        assertEquals(8081, link.port)
    }

    @Test
    fun anything_else_is_not_a_link() {
        for (typed in listOf(
            "", "  \n", "https://h/lier/ABCDEFGH", "leaf://h/autre/ABCDEFGH", "leaf://h",
            "leaf://h/lier/ABC", "leaf://h/lier/ABCDEFGHJ", "leaf://h/lier/ABCDEFG0",
            "leaf://h/lier/ABCDEFGH?empreinte=zz", "leaf://h/lier/ABCDEFGH?empreinte=abcd",
            "leaf://h/lier/ABCDEFGH?empreinte=01:23:45", "leaf://h/lier/ABCDEFGH?empreinte=",
            "leaf:///lier/ABCDEFGH", "leaf://a:b@h/lier/ABCDEFGH", "ABCD-EFGH",
        )) {
            assertNull("«$typed»", Link.read(typed))
        }
    }

    @Test fun the_addresses_that_may_be_plain_are_those_the_platform_lets_through() {
        // A host the link accepts as http that the network security file does not list is refused by the platform
        // when the connection is made, with a message nobody can read.
        val file = listOf("src/main/res/xml/network_security.xml", "app/src/main/res/xml/network_security.xml").map(::File).first { it.exists() }
        val listed = Regex("<domain[^>]*>([^<]+)</domain>").findAll(file.readText()).map { it.groupValues[1] }.toList()
        assertEquals(Link.PLAIN_HOSTS.sorted(), listed.sorted())
    }
}
