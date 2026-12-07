package github.pierrickbrd.leaf

import org.json.JSONObject
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Test
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit

/** What tells the server where the reader is: in order, for the library of the page turned, and owing what did not land. */
class ProgressWriterTest {
    private lateinit var server: LocalServer

    @Before fun start() { server = LocalServer() }
    @After fun stop() = server.close()

    private fun page(n: Int) = JSONObject().put("page", n)
    private fun patches() = server.heard.filter { it.method == "PATCH" }

    @Test fun writes_reach_the_server_in_the_order_they_were_asked() {
        // A slow first write must not be overtaken by the next: the page asked for on leaving would read the progress from before.
        val release = CountDownLatch(1)
        server.answer = { exchange ->
            if (exchange.requestURI.path.endsWith("/progress") && patches().size == 1) release.await(5, TimeUnit.SECONDS)
            server.send(exchange, 204)
        }
        val api = Api(FixedWire(server.address))
        ProgressWriter.send(api, "e1", page(1))
        while (patches().isEmpty()) Thread.sleep(5)
        ProgressWriter.send(api, "e1", page(2))
        Thread.sleep(200)
        assertEquals(1, patches().size)
        release.countDown()
        val after = CountDownLatch(1)
        ProgressWriter.afterWrites { after.countDown() }
        assertTrue(after.await(10, TimeUnit.SECONDS))
        assertEquals(listOf(1, 2), patches().map { JSONObject(it.body).getInt("page") })
    }

    @Test fun a_write_goes_to_the_library_of_the_page_turned_and_not_of_the_moment_it_gets_its_turn() {
        server.says(204)
        val api = Api(FixedWire(server.address))
        api.library = "personal:boss"
        ProgressWriter.send(api, "e1", page(3))
        api.library = null
        val after = CountDownLatch(1)
        ProgressWriter.afterWrites { after.countDown() }
        assertTrue(after.await(10, TimeUnit.SECONDS))
        assertEquals("personal:boss", patches().single().headers["x-leaf-library"])
    }

    @Test fun a_write_that_does_not_land_says_so_and_one_that_does_does_not() {
        val lost = java.util.concurrent.atomic.AtomicInteger()
        val api = Api(FixedWire(server.address))
        // The first write is refused, the next accepted: by the order they come in, not by when the test sets the answer.
        server.answer = { exchange -> server.send(exchange, if (server.heard.size == 1) 500 else 204) }
        ProgressWriter.send(api, "e1", page(1)) { lost.incrementAndGet() }
        ProgressWriter.send(api, "e1", page(2)) { lost.incrementAndGet() }
        val after = CountDownLatch(1)
        ProgressWriter.afterWrites { after.countDown() }
        assertTrue(after.await(10, TimeUnit.SECONDS))
        // The word that it was lost is said once the write is over, outside the line of the writes.
        val until = System.currentTimeMillis() + 5_000
        while (lost.get() == 0 && System.currentTimeMillis() < until) Thread.sleep(10)
        Thread.sleep(100)
        assertEquals(1, lost.get())
    }
}
