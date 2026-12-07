package github.pierrickbrd.leaf

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

/** The home knows, as the series page does, whether an edition mixes volumes and chapters. */
class HomeShapeTest {
    @get:org.junit.Rule val french = French()

    private fun volume(id: String, chapter: Boolean, borrowed: Boolean = true) =
        Volume(id, chapter, 1.0, null, 40, null).copy(borrowedCover = borrowed)

    @Test
    fun volumes_alone_or_chapters_alone_do_not_mix() {
        assertFalse(HomeModel.mixesKinds(listOf(volume("a", false), volume("b", false))))
        assertFalse(HomeModel.mixesKinds(listOf(volume("a", true), volume("b", true))))
    }

    @Test
    fun a_chapter_among_volumes_mixes() {
        assertTrue(HomeModel.mixesKinds(listOf(volume("a", false), volume("b", true))))
    }

    @Test
    fun an_offer_from_a_mixed_edition_says_what_kind_its_number_is() {
        val info = Info("s", "w", "S", null, emptyList(), emptyList(), null, null, null, null, null, emptyList(), null, null, 2, 0)
        val standing = SeriesModel.Standing(info, listOf(volume("a", false), volume("b", true)), mapOf("a" to Mark(40, 40, true)))
        val offer = HomeModel.offerOf(standing)!!
        assertEquals("b", offer.entryId)
        assertEquals(Words.coverWord(true), offer.coverWord)
    }
}
