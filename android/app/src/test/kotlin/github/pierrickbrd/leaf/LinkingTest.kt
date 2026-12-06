package github.pierrickbrd.leaf

import org.junit.Assert.assertEquals
import org.junit.Assert.assertThrows
import org.junit.Test
import java.security.cert.CertificateException
import java.security.cert.CertificateFactory
import java.security.cert.X509Certificate

class LinkingTest {
    @get:org.junit.Rule val french = French()

    @Test fun a_201_gives_the_key_and_the_name_the_server_kept() {
        val body = """{"key":"K","device":{"id":"d","name":"OnePlus","kind":"phone"}}"""
        assertEquals(Linked.Done("K", "OnePlus"), Linking.answer(201, body, null))
    }

    @Test fun a_taken_name_comes_back_as_the_holder_spells_it() {
        assertEquals(Linked.NameTaken("Bureau"), Linking.answer(409, """{"error":"name","name":"Bureau"}""", null))
    }

    @Test fun the_refusals_each_have_their_own_answer() {
        assertEquals(Linked.NameNotAccepted, Linking.answer(400, "{}", null))
        assertEquals(Linked.NoLongerValid, Linking.answer(410, "{}", null))
        assertEquals(Linked.TooManyTries(30), Linking.answer(429, "{}", "30"))
        assertEquals(Linked.TooManyTries(null), Linking.answer(429, "{}", "soon"))
    }

    @Test fun an_answer_that_is_not_leafs_is_nobody_answering() {
        assertEquals(Linked.NobodyAnswers, Linking.answer(201, "<html>", null))
        assertEquals(Linked.NobodyAnswers, Linking.answer(502, "", null))
        assertEquals(Linked.NobodyAnswers, Linking.answer(201, """{"key":"K"}""", null))
    }

    @Test fun every_way_to_fail_has_a_sentence_and_a_success_has_none() {
        assertEquals(null, Words.said(Linked.Done("K", "n")))
        assertEquals("Un autre appareil s’appelle déjà Bureau.", Words.said(Linked.NameTaken("Bureau")))
        assertEquals("Trop d’essais ratés depuis cet appareil. Attendez 30 secondes.", Words.said(Linked.TooManyTries(30)))
        assertEquals("Trop d’essais ratés depuis cet appareil. Attendez un instant.", Words.said(Linked.TooManyTries(null)))
    }

    // A throwaway self-signed certificate made for this test; it guards nothing.
    private val der = """
        -----BEGIN CERTIFICATE-----
        MIIBfjCCASWgAwIBAgIUXfiZjAliGR+zdtSVyj6/opfcbxowCgYIKoZIzj0EAwIw
        FDESMBAGA1UEAwwJbGVhZi10ZXN0MCAXDTI2MTIwNTEyMTk1MVoYDzIxMjYxMTEx
        MTIxOTUxWjAUMRIwEAYDVQQDDAlsZWFmLXRlc3QwWTATBgcqhkjOPQIBBggqhkjO
        PQMBBwNCAATsKj57vzgUFgKI9HQdK1uL0JMkF+P60zoTij+muVl+743N969xLrN3
        XdmjEF6ETvpEuKbXf6zgCGJz7rXSqXtTo1MwUTAdBgNVHQ4EFgQUKor4pYDymDYI
        tkgLzMEHOVJuQbowHwYDVR0jBBgwFoAUKor4pYDymDYItkgLzMEHOVJuQbowDwYD
        VR0TAQH/BAUwAwEB/zAKBggqhkjOPQQDAgNHADBEAiACVjNSujCHswnTRlASLUSf
        xTEQC47Eq5LCryi94VzA+AIgJHhB9MoSZ7JF8SrefuUjnBR90PQuCJsG5hOoWeTs
        G/c=
        -----END CERTIFICATE-----
    """.trimIndent()

    @Test fun only_the_pinned_certificate_is_trusted() {
        val certificate = CertificateFactory.getInstance("X.509")
            .generateCertificate(der.byteInputStream()) as X509Certificate
        val pin = Pinning.fingerprint(certificate)
        Pinning.Pinned(pin).checkServerTrusted(arrayOf(certificate), "ECDSA")
        assertThrows(CertificateException::class.java) {
            Pinning.Pinned("0".repeat(64)).checkServerTrusted(arrayOf(certificate), "ECDSA")
        }
    }
}
