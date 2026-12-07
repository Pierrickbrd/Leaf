package github.pierrickbrd.leaf

import org.json.JSONArray
import org.json.JSONException
import org.json.JSONObject

/**
 * A stretch of one work in a way through a universe. [volumes] is what the range counts: volumes, chapters, or
 * nothing for a whole work. A volume step names the edition it counts in ([seriesId]), « because volumes 1 to 7 is
 * not the same content in an edition of 42 and one of 34 »; a chapter step names none.
 */
data class WayStep(
    val workId: String, val work: String, val volumes: Boolean?, val seriesId: String?, val from: Double?, val to: Double?,
)

/** One named way through a universe: stretches of works in the order the author wrote them, a work possibly coming round twice. */
data class Order(val id: String, val name: String, val default: Boolean, val steps: List<WayStep>)

/** What a series page does with the ways its universe declares, as the desktop's `Elsewhere` does. */
object ReadingOrders {
    private fun number(o: JSONObject, key: String): Double? = if (o.has(key) && !o.isNull(key)) o.optDouble(key).takeUnless { it.isNaN() } else null

    /** An order or a step that cannot be read is left out, not the answer: the server only serves walkable ones. */
    fun parse(body: String): List<Order> = try {
        val all = JSONArray(body)
        (0 until all.length()).mapNotNull { at ->
            val o = all.optJSONObject(at) ?: return@mapNotNull null
            val steps = o.optJSONArray("steps") ?: return@mapNotNull null
            Order(
                o.getString("id"), o.getString("name"), o.optBoolean("default", false),
                (0 until steps.length()).mapNotNull { s ->
                    val step = steps.optJSONObject(s) ?: return@mapNotNull null
                    val work = step.optString("workId").takeIf { it.isNotEmpty() } ?: return@mapNotNull null
                    WayStep(
                        work, step.optString("work"),
                        when (step.optString("unit")) { "VOLUME" -> true; "CHAPTER" -> false; else -> null },
                        step.optString("seriesId").takeIf { it.isNotEmpty() }, number(step, "from"), number(step, "to"),
                    )
                },
            )
        }
    } catch (_: JSONException) { emptyList() }

    /** The one the file marks, and the first otherwise: a universe that declares a way means it to be walked. */
    fun chosen(orders: List<Order>, id: String?): Order? =
        orders.firstOrNull { it.id == id } ?: orders.firstOrNull { it.default } ?: orders.firstOrNull()

    /** The series a step is drawn with: the edition it names, or the work's first one when it names none. */
    fun seriesOf(step: WayStep, universe: List<Related>): Related? =
        if (step.seriesId != null) universe.firstOrNull { it.id == step.seriesId } else universe.firstOrNull { it.workId == step.workId }

    /**
     * Which step is « ici »: the first one on this series, or — when a work comes round twice — the one whose stretch
     * holds the volume being read, which tells where one stands in the universe.
     */
    fun hereStep(order: Order, hereId: String, reading: Double?): Int {
        var first = -1
        order.steps.forEachIndexed { at, step ->
            if (step.seriesId != hereId) return@forEachIndexed
            if (first < 0) first = at
            if (reading != null && step.from != null && step.to != null && reading >= step.from && reading <= step.to) return at
        }
        return first
    }

    /** What the way does not name, by work: one it sends round twice is inside it once, and this is what is outside. */
    fun outside(order: Order, universe: List<Related>, hereId: String): List<Related> {
        val walked = order.steps.map { it.workId }.toSet()
        return universe.filter { it.id != hereId && it.workId !in walked }
    }

    /** « tomes 7 à 12 », « chapitre 98 »: nothing for a whole work, which has no range to write. */
    fun range(step: WayStep): String {
        val from = step.from ?: return ""
        val to = step.to ?: return ""
        val volumes = step.volumes == true
        if (Math.abs(to - from) < 0.0001) return Words.stepOne(volumes, from)
        return Words.stepRun(volumes, from, to)
    }
}
