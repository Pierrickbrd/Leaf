package github.pierrickbrd.leaf

/** A link to whatever address a test names, with a key: what an [Api] needs to be built without a phone. */
class FakeWire(override var address: String? = null, override val fingerprint: String = "", var key: String? = "the-key") : Wire {
    override var kindKept = true
    override fun key() = key
    override fun keepKind() { kindKept = true }
}
