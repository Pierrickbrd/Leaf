package github.pierrickbrd.leaf

import java.net.URI

/** Release numbers, as `MAJOR.MINOR.PATCH`: what the desktop's `Updates` reads, so that both say the same of the same release. */
object Versions {
    private fun parts(version: String): List<Int>? {
        val each = version.trim().removePrefix("v").split('.')
        if (each.size != 3) return null
        return each.map { it.toIntOrNull()?.takeIf { n -> n >= 0 } ?: return null }
    }

    /** `MAJOR.MINOR.PATCH`, `v` dropped, out of a release's address (`…/releases/tag/v1.1.0`); nothing for anything else. */
    fun of(location: String): String? {
        val path = try { URI(location.trim()).path } catch (_: Exception) { return null } ?: return null
        val read = parts(path.trimEnd('/').substringAfterLast('/')) ?: return null
        return read.joinToString(".")
    }

    /** Whether [latest] is a later release than [current]; one that cannot be read never is. */
    fun newer(latest: String, current: String): Boolean {
        val l = parts(latest) ?: return false
        val c = parts(current) ?: return false
        for (i in 0..2) if (l[i] != c[i]) return l[i] > c[i]
        return false
    }

    /**
     * Whether a server of release [server] is older than this application by a minor release or more — the day the
     * two stopped saying the same things. A patch apart is not: a fix on one side asks nothing of the other.
     */
    fun behind(server: String, application: String): Boolean {
        val s = parts(server) ?: return false
        val a = parts(application) ?: return false
        return s[0] < a[0] || (s[0] == a[0] && s[1] < a[1])
    }

    /** The digest `SHA256SUMS` gives [file], lower-case hex, or nothing when it names it not (`sha256sum`'s own lines). */
    fun digestFor(sums: String, file: String): String? {
        for (line in sums.lines()) {
            val words = line.trim().split(' ').filter { it.isNotEmpty() }
            if (words.size < 2) continue
            val name = words.last().removePrefix("*")
            val digest = words.first().lowercase()
            if (name == file && digest.length == 64 && digest.all { it in '0'..'9' || it in 'a'..'f' }) return digest
        }
        return null
    }

    /** What a release carries for this phone: the release's own `VERSION` is in the name, as the Windows installer's is. */
    fun apk(version: String) = "Leaf-$version-android.apk"
}
