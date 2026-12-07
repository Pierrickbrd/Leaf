package github.pierrickbrd.leaf

import org.junit.Assert.assertEquals
import org.junit.Test

class UntilDisposedTest {
    @Test fun an_answer_that_comes_after_the_screen_left_binds_nothing() {
        // The camera provider answered after the page was gone and bound the camera for a screen no longer there.
        val screen = UntilDisposed()
        var bound = 0
        val answer = screen.guard { bound++ }
        screen.dispose()
        answer.run()
        assertEquals(0, bound)
    }

    @Test fun an_answer_that_comes_while_the_screen_is_there_binds_once() {
        var bound = 0
        UntilDisposed().guard { bound++ }.run()
        assertEquals(1, bound)
    }
}
