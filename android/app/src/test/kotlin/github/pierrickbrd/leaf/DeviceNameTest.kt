package github.pierrickbrd.leaf

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test

/** The name of a device goes to the server as the desktop sends it: trimmed, and never empty. */
class DeviceNameTest {
    @Test
    fun a_name_is_sent_trimmed() = assertEquals("Salon", Devices.nameSent("  Salon \n"))

    @Test
    fun a_name_of_blanks_is_not_sent() = assertNull(Devices.nameSent("   "))
}
