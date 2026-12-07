package github.pierrickbrd.leaf

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class HomeModelTest {
    @get:org.junit.Rule val french = French()

    private fun row(series: String, id: String, reason: String, number: String = "2", title: String? = "Artic Nation", page: Int? = 34) = """
        {"seriesId":"s-$series","seriesName":"$series","reason":"$reason",
         "entry":{"id":"$id","type":"VOLUME","number":$number,"title":${title?.let { "\"$it\"" } ?: "null"},"pageCount":56},
         "progress":${if (page == null) "null" else """{"entryId":"$id","page":$page,"pageCount":56,"finished":false,"updatedAt":1}"""}}
    """

    private fun next(vararg rows: String) = HomeModel.parseNext("[${rows.joinToString(",")}]")!!

    @Test fun a_reading_is_read_with_its_label_and_how_far_it_goes() {
        val offer = next(row("Blacksad", "e1", "IN_PROGRESS")).single()
        assertEquals("Tome 2 · Artic Nation", offer.label)
        assertEquals(34, offer.page)
        assertEquals(56, offer.pageCount)
        assertEquals(34f / 56f, offer.fraction, 0.0001f)
        assertTrue(offer.inProgress)
    }

    @Test fun a_webtoon_is_known_from_the_line_that_offers_it_and_not_from_a_second_question() {
        val line = row("Tour", "e3", "IN_PROGRESS").replace("\"reason\"", "\"seriesMedium\":\"webtoon\",\"reason\"")
        assertTrue(next(line).single().webtoon)
        assertFalse(next(row("Blacksad", "e1", "IN_PROGRESS")).single().webtoon)
    }

    @Test fun a_volume_not_started_has_no_progress_and_takes_its_page_count_from_the_file() {
        val offer = next(row("Naruto", "e2", "NEXT_UP", number = "9", title = null, page = null)).single()
        assertEquals("Tome 9", offer.label)
        assertEquals(56, offer.pageCount)
        assertEquals(0f, offer.fraction, 0f)
    }

    @Test fun the_first_reading_is_resumed_the_others_are_under_way_and_what_follows_is_up_next() {
        val home = HomeModel.settle(
            next(row("A", "1", "IN_PROGRESS"), row("B", "2", "NEXT_UP"), row("C", "3", "IN_PROGRESS")), null,
        ) as Home.Reading
        assertEquals("A", home.resume?.seriesName)
        assertEquals(listOf("C"), home.inProgress.map { it.seriesName })
        assertEquals(listOf("B"), home.upNext.map { it.seriesName })
    }

    @Test fun the_series_read_last_is_resumed_even_when_it_has_no_volume_open_and_another_has() {
        // « Aube » just had its volume finished, « Voyageurs » was left half-read before: the band is « Aube ».
        val home = HomeModel.settle(next(row("Aube", "2", "NEXT_UP"), row("Voyageurs", "1", "IN_PROGRESS")), null) as Home.Reading
        assertEquals("Aube", home.resume?.seriesName)
        assertEquals(listOf("Voyageurs"), home.inProgress.map { it.seriesName })
        assertEquals(emptyList<Offer>(), home.upNext)
    }

    @Test fun without_a_reading_in_the_middle_resume_offers_what_follows_the_last_one_read() {
        val home = HomeModel.settle(next(row("B", "2", "NEXT_UP"), row("C", "5", "NEXT_UP")), null) as Home.Reading
        assertEquals("B", home.resume?.seriesName)
        // What « Reprendre » says is not said again under « À suivre ».
        assertEquals(listOf("C"), home.upNext.map { it.seriesName })
    }

    @Test fun a_single_followed_volume_is_resumed_and_leaves_nothing_to_follow() {
        val home = HomeModel.settle(next(row("B", "2", "NEXT_UP")), null) as Home.Reading
        assertEquals("B", home.resume?.seriesName)
        assertEquals(emptyList<Offer>(), home.upNext)
    }

    @Test fun only_the_series_added_within_thirty_days_stand_under_the_reading() {
        val now = 100L * 24 * 60 * 60 * 1000
        val day = 24L * 60 * 60 * 1000
        val added = Pair(listOf(Added("new", "Récente", 3, addedAt = now - 2 * day), Added("old", "Ancienne", 9, addedAt = now - 60 * day)), 2)
        val home = HomeModel.settle(next(row("B", "2", "NEXT_UP")), added, now) as Home.Reading
        assertEquals(listOf("new"), home.added.map { it.seriesId })
    }

    @Test fun nothing_to_read_shows_the_newest_series_or_says_the_shelf_is_empty() {
        val added = HomeModel.parseAdded("""{"items":[{"id":"s1","name":"Dragon Ball","entryCount":42,"ownedVolumes":42}],"total":1,"page":0,"size":12}""")!!
        assertEquals(listOf(Added("s1", "Dragon Ball", 42)), (HomeModel.settle(emptyList(), added) as Home.NothingStarted).added)
        val none = HomeModel.parseAdded("""{"items":[],"total":0,"page":0,"size":12}""")
        assertEquals(Home.EmptyShelf, HomeModel.settle(emptyList(), none))
        assertEquals("a shelf that could not be read is not a shelf", Home.EmptyShelf, HomeModel.settle(emptyList(), null))
    }

    @Test fun a_broken_answer_is_none() {
        assertNull(HomeModel.parseNext("<html>"))
        assertNull(HomeModel.parseAdded("{}"))
    }

    @Test fun numbers_and_counts_are_written_the_french_way() {
        assertEquals("Tome 2,5", Words.entryLabel(false, 2.5, null))
        assertEquals("Chapitre 98 · Le départ", Words.entryLabel(true, 98.0, "Le départ"))
        assertEquals("Titre seul", Words.entryLabel(false, null, "Titre seul"))
        assertEquals("Tome 4 · p. 12/48", Words.pageShort("Tome 4", 12, 48))
    }

    @Test fun a_series_always_gets_the_same_tint() {
        assertEquals(tintName("Blacksad"), tintName("Blacksad"))
        assertTrue(tintName("Blacksad") in Profiles.colors)
    }
}

class HomePatchTest {
    private fun offer(series: String, reading: Boolean) = Offer(series, series, "e-$series", "Tome 1", if (reading) 5 else 0, 40, reading)
    private val home = Home.Reading(offer("a", true), listOf(offer("b", true)), listOf(offer("c", false), offer("d", false)))

    @Test
    fun a_series_marked_read_leaves_every_list_and_the_others_stay_where_they_are() {
        val now = HomeModel.patched(home, "b", null) as Home.Reading
        assertEquals("a", now.resume?.seriesId)
        assertEquals(emptyList<Offer>(), now.inProgress)
        assertEquals(listOf("c", "d"), now.upNext.map { it.seriesId })
    }

    @Test
    fun the_following_volume_of_a_series_leads_as_the_series_read_last() {
        val now = HomeModel.patched(home, "c", offer("c", false).copy(entryId = "e2")) as Home.Reading
        // The series just read is the one read last: its next volume leads, and the others keep their order after it.
        assertEquals("e2", now.resume?.entryId)
        assertEquals(listOf("a", "b"), now.inProgress.map { it.seriesId })
        assertEquals(listOf("e-d"), now.upNext.map { it.entryId })
    }

    @Test
    fun a_series_opened_in_the_middle_comes_first_in_what_is_in_progress() {
        val now = HomeModel.patched(home, "d", offer("d", true)) as Home.Reading
        assertEquals("d", now.resume?.seriesId)
        assertEquals(listOf("a", "b"), now.inProgress.map { it.seriesId })
        assertEquals(listOf("c"), now.upNext.map { it.seriesId })
    }

    @Test
    fun a_home_left_with_nothing_asks_again_and_one_not_reading_does_too() {
        val single = Home.Reading(null, emptyList(), listOf(offer("c", false)))
        assertEquals(null, HomeModel.patched(single, "c", null))
        assertEquals(null, HomeModel.patched(Home.Loading, "c", null))
    }
}

class ShelfFitsTest {
    @get:org.junit.Rule val french = French()

    private fun card(started: Boolean, finished: Boolean) = SeriesCard("s", "S", 3, Noun.Volume, started, finished, 0f)

    @Test
    fun a_card_leaves_a_filter_it_no_longer_fits() {
        assertEquals(false, ShelfModel.fits(card(false, true), ReadFilter.Unread))
        assertEquals(true, ShelfModel.fits(card(false, true), ReadFilter.Done))
        assertEquals(true, ShelfModel.fits(card(true, false), ReadFilter.InProgress))
        assertEquals(true, ShelfModel.fits(card(true, false), ReadFilter.All))
    }

    @Test fun nobody_answering_does_not_blank_a_home_that_is_drawn() {
        val drawn = Home.Reading(null, emptyList(), emptyList())
        assertEquals(drawn, HomeModel.keeping(drawn, Home.Unreachable))
        assertEquals(Home.Unreachable, HomeModel.keeping(Home.Loading, Home.Unreachable))
        assertEquals(Home.Unreachable, HomeModel.keeping(Home.Unreachable, Home.Unreachable))
        assertEquals(drawn, HomeModel.keeping(Home.Loading, drawn))
    }
}
