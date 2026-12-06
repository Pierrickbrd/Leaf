package github.pierrickbrd.leaf

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class VersionsTest {
    @Test
    fun the_version_is_read_out_of_the_address_of_the_release() {
        assertEquals("1.1.0", Versions.of("https://github.com/Pierrickbrd/Leaf/releases/tag/v1.1.0"))
        assertEquals("1.1.0", Versions.of("https://github.com/Pierrickbrd/Leaf/releases/tag/v1.1.0/"))
        assertEquals("2.0.13", Versions.of("  https://example.org/releases/tag/2.0.13 "))
        assertNull(Versions.of("https://github.com/Pierrickbrd/Leaf/releases"))
        assertNull(Versions.of("https://github.com/Pierrickbrd/Leaf/releases/tag/nightly"))
        assertNull(Versions.of("https://github.com/Pierrickbrd/Leaf/releases/tag/v1.1"))
        assertNull(Versions.of("not an address at all"))
    }

    @Test
    fun a_later_release_is_one_that_compares_greater_and_one_that_cannot_be_read_never_is() {
        assertTrue(Versions.newer("1.1.0", "1.0.2"))
        assertTrue(Versions.newer("1.0.10", "1.0.9"))
        assertTrue(Versions.newer("2.0.0", "1.9.9"))
        assertFalse(Versions.newer("1.0.2", "1.0.2"))
        assertFalse(Versions.newer("1.0.1", "1.0.2"))
        assertFalse(Versions.newer("garbage", "1.0.2"))
        assertFalse(Versions.newer("1.1.0", "garbage"))
    }

    @Test
    fun a_server_is_behind_from_a_minor_release_apart_and_not_for_a_patch() {
        assertTrue(Versions.behind("1.0.2", "1.1.0"))
        assertTrue(Versions.behind("1.9.0", "2.0.0"))
        assertFalse(Versions.behind("1.1.0", "1.1.3"))
        assertFalse(Versions.behind("1.2.0", "1.1.0"))
        assertFalse(Versions.behind("1.1.0", "1.1.0"))
        assertFalse(Versions.behind("dev", "1.1.0"))
    }

    @Test
    fun the_digest_is_the_one_the_sums_give_for_exactly_that_file() {
        val digest = "a".repeat(64)
        val other = "b".repeat(64)
        val sums = "$other  Leaf-1.1.0-windows-x64.exe\n$digest *Leaf-1.1.0-android.apk\n${"c".repeat(64)}  old-Leaf-1.1.0-android.apk\n"
        assertEquals(digest, Versions.digestFor(sums, "Leaf-1.1.0-android.apk"))
        // A name that only ends like this one is another file.
        assertNull(Versions.digestFor(sums, "Leaf-1.1.0-android.apk.sig"))
        assertNull(Versions.digestFor("${"z".repeat(64)}  Leaf-1.1.0-android.apk", "Leaf-1.1.0-android.apk"))
        assertNull(Versions.digestFor("${"a".repeat(63)}  Leaf-1.1.0-android.apk", "Leaf-1.1.0-android.apk"))
        // A digest written in capitals is the same digest.
        assertEquals("c".repeat(64), Versions.digestFor("${"C".repeat(64)}  old-Leaf-1.1.0-android.apk", "old-Leaf-1.1.0-android.apk"))
    }

    @Test
    fun the_files_of_a_release_are_beside_its_page_under_download() {
        assertEquals("https://github.com/Pierrickbrd/Leaf/releases/download/v1.1.0/", Releases.filesOf("https://github.com/Pierrickbrd/Leaf/releases/tag/v1.1.0"))
        assertEquals("Leaf-1.1.0-android.apk", Versions.apk("1.1.0"))
    }

    @Test
    fun a_server_says_its_release_in_health_or_does_not() {
        assertEquals("1.0.2", LibraryModel.versionOf("""{"status":"ok","version":"1.0.2"}"""))
        assertNull(LibraryModel.versionOf("""{"status":"ok"}"""))
        assertNull(LibraryModel.versionOf("not json"))
    }
}
