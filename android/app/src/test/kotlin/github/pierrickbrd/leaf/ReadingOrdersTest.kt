package github.pierrickbrd.leaf

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test

class ReadingOrdersTest {
    @get:Rule val french = French()

    private fun related(id: String, work: String) = Related(id, work, "Série $id", "", false)

    private val body = """[
      {"id":"publication","name":"Ordre de publication","steps":[
        {"workId":"w1","work":"Premier","unit":"VOLUME","seriesId":"s1","from":1,"to":3},
        {"workId":"w2","work":"Second","seriesId":"s2"},
        {"workId":"w1","work":"Premier","unit":"VOLUME","seriesId":"s1","from":4,"to":4}]},
      {"id":"chrono","name":"Chronologique","default":true,"steps":[
        {"workId":"w2","work":"Second","unit":"CHAPTER","from":98,"to":110.5}]}
    ]"""

    @Test
    fun the_ways_are_read_with_their_steps_and_what_each_counts() {
        val orders = ReadingOrders.parse(body)
        assertEquals(listOf("publication", "chrono"), orders.map { it.id })
        assertEquals(listOf(true, null, true), orders[0].steps.map { it.volumes })
        assertEquals(false, orders[1].steps[0].volumes)
        assertNull(orders[0].steps[1].from)
        assertEquals("s1", orders[0].steps[0].seriesId)
        assertNull(orders[1].steps[0].seriesId)
    }

    @Test
    fun an_answer_that_is_not_a_list_of_ways_is_no_way() {
        assertTrue(ReadingOrders.parse("not json").isEmpty())
        assertTrue(ReadingOrders.parse("{}").isEmpty())
        assertTrue(ReadingOrders.parse("[]").isEmpty())
    }

    @Test
    fun the_way_the_file_marks_is_walked_and_the_first_otherwise() {
        val orders = ReadingOrders.parse(body)
        assertEquals("chrono", ReadingOrders.chosen(orders, null)?.id)
        assertEquals("publication", ReadingOrders.chosen(orders, "publication")?.id)
        assertEquals("chrono", ReadingOrders.chosen(orders, "gone")?.id)
        assertEquals("publication", ReadingOrders.chosen(orders.map { it.copy(default = false) }, null)?.id)
        assertNull(ReadingOrders.chosen(emptyList(), null))
    }

    @Test
    fun a_step_is_drawn_with_the_edition_it_names_or_the_first_of_its_work() {
        val universe = listOf(related("s1", "w1"), related("s2b", "w2"), related("s2", "w2"))
        val steps = ReadingOrders.parse(body)[0].steps
        assertEquals("s1", ReadingOrders.seriesOf(steps[0], universe)?.id)
        // A whole work names no edition: the first one of that work.
        assertEquals("s2b", ReadingOrders.seriesOf(WayStep("w2", "Second", null, null, null, null), universe)?.id)
        assertNull(ReadingOrders.seriesOf(WayStep("w9", "Absent", null, null, null, null), universe))
    }

    @Test
    fun a_work_that_comes_round_twice_is_here_where_the_volume_being_read_stands() {
        val way = ReadingOrders.parse(body)[0]
        assertEquals(0, ReadingOrders.hereStep(way, "s1", null))
        assertEquals(0, ReadingOrders.hereStep(way, "s1", 2.0))
        assertEquals(2, ReadingOrders.hereStep(way, "s1", 4.0))
        assertEquals(1, ReadingOrders.hereStep(way, "s2", 9.0))
        assertEquals(-1, ReadingOrders.hereStep(way, "s9", null))
    }

    @Test
    fun what_the_way_does_not_name_is_outside_it_by_work() {
        val way = ReadingOrders.parse(body)[0]
        val universe = listOf(related("s1", "w1"), related("s2", "w2"), related("s3", "w3"), related("s3b", "w3"))
        assertEquals(listOf("s3", "s3b"), ReadingOrders.outside(way, universe, "s1").map { it.id })
        // The series being read is never offered as somewhere else to go.
        assertEquals(listOf("s3b"), ReadingOrders.outside(way.copy(steps = way.steps.take(1)), universe.filter { it.id != "s2" && it.id != "s3" }, "s1").map { it.id })
    }

    @Test
    fun a_range_is_written_in_the_unit_it_counts_and_not_at_all_for_a_whole_work() {
        val steps = ReadingOrders.parse(body).flatMap { it.steps }
        assertEquals("tomes 1 à 3", ReadingOrders.range(steps[0]))
        assertEquals("", ReadingOrders.range(steps[1]))
        assertEquals("tome 4", ReadingOrders.range(steps[2]))
        assertEquals("chapitres 98 à 110,5", ReadingOrders.range(steps[3]))
        assertEquals("tomes 1 à 3 · ici", Words.hereToo("tomes 1 à 3"))
        assertEquals("ici", Words.hereToo(""))
    }

    @Test
    fun a_series_says_which_universe_it_is_in_by_id_and_which_work_it_is_of() {
        assertEquals("u1", SeriesModel.parseInfo("""{"id":"s1","workId":"w1","name":"A","universe":"U","universeId":"u1"}""")?.universeId)
        assertNull(SeriesModel.parseInfo("""{"id":"s1","workId":"w1","name":"A","universe":null,"universeId":null}""")?.universeId)
        val items = SeriesModel.parseRelated("""{"items":[{"id":"s1","workId":"w1","name":"A"},{"id":"s2","workId":"w2","name":"B"}]}""", setOf("s2"))
        assertEquals(listOf("w1"), items.map { it.workId })
    }
}
