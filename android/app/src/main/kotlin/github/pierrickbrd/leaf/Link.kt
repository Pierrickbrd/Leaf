package github.pierrickbrd.leaf

/**
 * What a `leaf://HOST[:PORT]/lier/CODE[?empreinte=SHA256]` link says: where the server is, the
 * code that links this device once, and the fingerprint of the certificate to trust.
 *
 * The same rules as the desktop's (`desktop/src/Link.cpp`, which is the authority): the client
 * takes the whole link, never the code alone, since the link also carries the address and the
 * fingerprint.
 */
data class Link(
    /** `https://host[:port]`, or `http://` for the loopback, which is how a tunnel is linked. */
    val address: String,
    val host: String,
    val port: Int,
    val code: String,
    /** 64 lowercase hexadecimal characters, or empty when a public authority vouches for it. */
    val fingerprint: String,
) {
    companion object {
        // Leaves out I, L, O, 0 and 1: letters a person would mistake for one another when
        // reading a code off one screen onto another.
        private val CODE = Regex("^[ABCDEFGHJKMNPQRSTUVWXYZ23456789]{8}$")
        private val FINGERPRINT = Regex("^[0-9a-f]{64}$")
        private val LINK = Regex(
            "^leaf://(\\[[0-9a-f:.]+]|[^/:?#@\\[\\]]+)(?::(\\d{1,5}))?(/[^?#]*)?(?:\\?([^#]*))?$",
            RegexOption.IGNORE_CASE,
        )

        private fun loopback(host: String) = host == "127.0.0.1" || host == "localhost" || host == "::1"

        /** The fingerprint a query carries: empty when it carries none, `null` when what it carries is not one. */
        private fun fingerprintIn(query: String): String? {
            val pin = query.split('&').firstOrNull { it.substringBefore('=') == "empreinte" } ?: return ""
            return pin.substringAfter('=', "").lowercase().takeIf { FINGERPRINT.matches(it) }
        }

        fun read(typed: String): Link? {
            // Whitespace anywhere, not only at the ends: a link wrapped by a mail client or a
            // chat arrives with a line break in the middle, and no part of a valid link holds
            // a space.
            val text = typed.filterNot { it.isWhitespace() }
            val found = LINK.matchEntire(text) ?: return null

            val rawHost = found.groupValues[1].lowercase()
            val host = rawHost.removePrefix("[").removeSuffix("]")
            if (host.isEmpty()) return null
            val given = found.groupValues[2].takeIf { it.isNotEmpty() }?.toInt()
            if (given != null && given !in 1..65535) return null

            // `/lier/CODE`, with a slash after it tolerated.
            val path = found.groupValues[3].removeSuffix("/")
            if (!path.startsWith("/lier/")) return null
            val code = path.removePrefix("/lier/").replace("-", "").uppercase()
            if (!CODE.matches(code)) return null

            val fingerprint = fingerprintIn(found.groupValues[4]) ?: return null

            val plain = loopback(host)
            val port = given ?: if (plain) 80 else 443
            val shown = if (host.contains(':')) "[$host]" else host
            val suffix = if (given != null && !(given == 443 && !plain)) ":$given" else ""
            val address = (if (plain) "http" else "https") + "://" + shown + suffix
            return Link(address, host, port, code, fingerprint)
        }
    }
}
