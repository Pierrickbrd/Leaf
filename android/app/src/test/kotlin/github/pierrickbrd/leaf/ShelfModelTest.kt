package github.pierrickbrd.leaf

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class ShelfModelTest {
    @get:org.junit.Rule val french = French()

    @Test fun a_series_page_gives_its_cards_and_how_far_each_is_read() {
        val page = ShelfModel.parseSeries(
            """{"items":[
              {"id":"a","name":"Dragon Ball","entryCount":4,"readStatus":"IN_PROGRESS","readEntries":1,"partRead":0.5},
              {"id":"b","name":"Naruto","entryCount":2,"readStatus":"READ","readEntries":2},
              {"id":"c","name":"Parasite","entryCount":3}],"total":9,"page":0,"size":60}""",
        )!!
        assertEquals(9, page.total)
        assertEquals(listOf("Dragon Ball", "Naruto", "Parasite"), page.cards.map { it.name })
        assertEquals(0.375f, page.cards[0].howFar, 0.0001f)
        assertTrue(page.cards[0].started)
        assertTrue(page.cards[1].finished)
        assertFalse("never opened", page.cards[2].started || page.cards[2].finished)
        assertEquals(0f, page.cards[2].howFar, 0f)
    }

    @Test fun a_broken_answer_is_none_not_an_empty_shelf() {
        assertNull(ShelfModel.parseSeries("<html>"))
        assertNull(ShelfModel.parseSeries("""{"items":[]}"""))
        assertNull(ShelfModel.parseSearch("[]"))
    }

    @Test fun the_filters_of_the_shelf_and_of_the_search_are_written_alike() {
        val narrowing = Narrowing().toggled(Axis.Medium, "manga").toggled(Axis.Medium, "bd").toggled(Axis.Genre, "Science-fiction")
        val tail = ShelfModel.filters(ReadFilter.InProgress, narrowing)
        assertEquals("&read=IN_PROGRESS&medium=manga&medium=bd&genre=Science-fiction", tail)
        assertTrue(ShelfModel.seriesPath(ReadFilter.All, Narrowing(), Sorting.Added, 2).startsWith("/series?sort=added&page=2&size=60"))
        assertEquals(
            "/search?q=l%27attaque+des&page=0&size=40&kind=EDITION&kind=ENTRY",
            ShelfModel.searchPath("l'attaque des", listOf("EDITION", "ENTRY"), ReadFilter.All, Narrowing()),
        )
    }

    @Test fun picking_a_value_twice_takes_it_back_and_an_emptied_axis_goes() {
        val one = Narrowing().toggled(Axis.Genre, "Polar")
        assertTrue(one.active)
        assertTrue(one.has(Axis.Genre, "Polar"))
        val none = one.toggled(Axis.Genre, "Polar")
        assertFalse(none.active)
        assertEquals(Narrowing(), none)
    }

    @Test fun the_facets_are_read_by_axis_and_their_words_are_french() {
        val facets = ShelfModel.parseFacets(
            """{"media":[{"value":"bd","count":11}],"statuses":[{"value":"hiatus","count":3}],"genres":[{"value":"Polar","count":6}]}""",
        )!!
        assertEquals(listOf(Facet("bd", 11)), facets[Axis.Medium])
        assertEquals(emptyList<Facet>(), facets[Axis.Author])
        assertEquals("BD", ShelfModel.facetWord(Axis.Medium, "bd"))
        assertEquals("En pause", ShelfModel.facetWord(Axis.Status, "hiatus"))
        assertEquals("Polar", ShelfModel.facetWord(Axis.Genre, "Polar"))
        assertEquals("unknown word shown as it came", "kodomo", ShelfModel.facetWord(Axis.Medium, "kodomo"))
    }

    @Test fun a_search_page_tells_files_from_series_and_guesses_from_matches() {
        val result = ShelfModel.parseSearch(
            """{"items":[
              {"kind":"EDITION","id":"s1","label":"Blacksad","seriesId":"s1","seriesName":"Blacksad"},
              {"kind":"ENTRY","id":"e1","label":"Artic Nation","seriesId":"s1","seriesName":"Blacksad","entryKind":"VOLUME","entryNumber":2,"entryPageCount":56},
              {"kind":"EDITION","id":"s2","label":"Black Butler","approximate":true}],
              "total":2,"fileTotal":1,"page":0,"size":40}""",
        )!!
        assertEquals(2, result.total)
        assertEquals(1, result.files)
        assertTrue(result.hits[0].isSeries)
        assertEquals("e1", result.hits[1].coverEntry)
        assertEquals("Blacksad · Tome 2", ShelfModel.fileLine(result.hits[1]))
        assertTrue(result.hits[2].approximate)
    }

    @Test fun counts_are_said_in_the_singular_when_there_is_one() {
        assertEquals("Afficher 1 série", Words.showSeries(1))
        assertEquals("Afficher 18 séries", Words.showSeries(18))
        assertEquals("1 page", Words.pagesCount(1))
        assertEquals("Séries · 2", Words.searchTab("Séries", 2))
        assertEquals("Aperçu", Words.searchTab("Aperçu", null))
    }
}
