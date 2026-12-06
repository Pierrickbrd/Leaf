package github.pierrickbrd.leaf

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Test

class LibraryModelTest {
    private val health = """{"status":"ok","api":1,"format":1,"library":6,"version":"1.0.1"}"""
    private val scan = """{"state":"DONE","startedAt":1,"finishedAt":99,"report":{"counts":{"universes":0,"works":6,"editions":6,"entries":21,"chapters":0,"pages":168,"reanalysed":21,"progressCarried":6,"progressLost":1},"findings":[{"kind":"MISSING_METADATA","total":12,"items":["a","b"]}]}}"""

    @Test fun reads_what_the_server_and_the_last_scan_say() {
        val info = LibraryModel.parse(health, scan)!!
        assertEquals("1.0.1", info.serverVersion)
        assertEquals(99L, info.finishedAt)
        assertEquals(Counts(0, 6, 21, 0, 168, 6, 1), info.counts)
        assertEquals(listOf(Finding("MISSING_METADATA", 12, listOf("a", "b"))), info.findings)
    }

    @Test fun a_server_that_never_scanned_has_no_counts_and_no_date() {
        val info = LibraryModel.parse(health, """{"state":"IDLE","startedAt":null,"finishedAt":null}""")!!
        assertNull(info.counts)
        assertNull(info.finishedAt)
        assertEquals(emptyList<Finding>(), info.findings)
    }

    @Test fun an_answer_that_is_not_json_is_not_understood() {
        assertNull(LibraryModel.parse("<html>", scan))
        assertNotNull(LibraryModel.parse(health, """{}"""))
    }
}
