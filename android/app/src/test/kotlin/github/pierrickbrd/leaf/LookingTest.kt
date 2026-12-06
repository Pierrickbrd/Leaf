package github.pierrickbrd.leaf

import org.junit.Assert.assertEquals
import org.junit.Test

class LookingTest {
    @get:org.junit.Rule val french = French()

    @Test fun a_library_says_how_many_series_it_holds() {
        assertEquals(Looked.Found(24), Looking.answer("""{"status":"ok","api":1,"format":3,"library":24}"""))
    }

    @Test fun a_server_answering_over_an_empty_library_is_still_found_with_none() {
        assertEquals(Looked.Found(0), Looking.answer("""{"status":"ok","library":0}"""))
    }

    @Test fun whatever_is_not_a_leaf_answer_is_nobody() {
        assertEquals(Looked.NobodyAnswers, Looking.answer("<html>welcome</html>"))
        assertEquals(Looked.NobodyAnswers, Looking.answer("""{"status":"starting","library":3}"""))
        assertEquals(Looked.NobodyAnswers, Looking.answer("""{"status":"ok"}"""))
    }

    @Test fun the_detail_under_the_found_library_says_verified_only_when_pinned() {
        assertEquals("Vérifiée · 24 séries", Words.foundDetail(true, 24))
        assertEquals("1 série", Words.foundDetail(false, 1))
        assertEquals("Aucune série", Words.foundDetail(false, 0))
    }
}
