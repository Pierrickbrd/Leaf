package github.pierrickbrd.leaf

/**
 * An ISBN read as the EAN-13 printed on the back of the book: its bars, and the number shown beside them.
 * The same rules as the desktop's `Isbn`: a number that is not an ISBN draws no bars (a wrong length,
 * a letter, a check digit that does not add up, an EAN outside 978 and 979), since a barcode drawn over
 * a typo would make the typo look certified; and hyphens are shown when the file wrote them, never invented.
 */
object Ean {
    class Bar(val from: Int, val width: Int, val guard: Boolean)
    class Code(val digits: String, val modules: String, val bars: List<Bar>, val lines: List<String>)

    private val left = listOf("0001101", "0011001", "0010011", "0111101", "0100011", "0110001", "0101111", "0111011", "0110111", "0001011")
    private val even = listOf("0100111", "0110011", "0011011", "0100001", "0011101", "0111001", "0000101", "0010001", "0001001", "0010111")
    private val right = listOf("1110010", "1100110", "1101100", "1000010", "1011100", "1001110", "1010000", "1000100", "1001000", "1110100")
    private val parity = listOf("LLLLLL", "LLGLGG", "LLGGLG", "LLGGGL", "LGLLGG", "LGGLLG", "LGGGLL", "LGLGLG", "LGLGGL", "LGGLGL")

    private fun isGuard(at: Int) = at < 3 || at in 45..49 || at >= 92
    private fun digitAt(s: String, i: Int) = s[i] - '0'

    /** The check digit of twelve digits. */
    fun check(twelve: String): Char {
        val sum = twelve.mapIndexed { i, c -> (c - '0') * (if (i % 2 == 0) 1 else 3) }.sum()
        return '0' + (10 - sum % 10) % 10
    }

    private fun isbn10Holds(ten: String): Boolean {
        val sum = ten.mapIndexed { i, c -> (if (c == 'X' || c == 'x') 10 else c - '0') * (10 - i) }.sum()
        return sum % 11 == 0
    }

    private fun groupsOf(written: String): List<String> = written.trim().split(Regex("[-\\s]+")).filter { it.isNotEmpty() }

    fun read(written: String): Code? {
        val groups = groupsOf(written)
        val bare = groups.joinToString("")
        val (digits, hyphenated) = when (bare.length) {
            13 -> thirteen(bare, groups)
            10 -> ten(bare, groups)
            else -> null
        } ?: return null
        val lines = hyphenated.ifEmpty { listOf("${digits.take(3)} ${digits.substring(3, 7)}", "${digits.substring(7, 12)} ${digits.substring(12)}") }
        val modules = modulesOf(digits)
        return Code(digits, modules, barsOf(modules), lines)
    }

    /** The digits of a written EAN-13 and the two lines it was hyphenated into, if it was; `null` when it is not one. */
    private fun thirteen(bare: String, groups: List<String>): Pair<String, List<String>>? {
        if (!bare.all { it in '0'..'9' } || check(bare.take(12)) != bare[12]) return null
        if (!bare.startsWith("978") && !bare.startsWith("979")) return null
        val lines = if (groups.size == 5) listOf(groups.take(3).joinToString("-"), groups.drop(3).joinToString("-")) else emptyList()
        return bare to lines
    }

    /** The same for an ISBN-10, which is read as the EAN-13 it is the old way of writing. */
    private fun ten(bare: String, groups: List<String>): Pair<String, List<String>>? {
        if (!bare.take(9).all { it in '0'..'9' } || !(bare[9] in '0'..'9' || bare[9] == 'X' || bare[9] == 'x') || !isbn10Holds(bare)) return null
        val twelve = "978" + bare.take(9)
        val digits = twelve + check(twelve)
        val lines = if (groups.size == 4 && groups[3].length == 1) listOf("978-${groups[0]}-${groups[1]}", "${groups[2]}-${digits.last()}") else emptyList()
        return digits to lines
    }

    /** The 95 modules of thirteen digits. */
    fun modulesOf(digits: String): String {
        val sb = StringBuilder("101")
        val pattern = parity[digitAt(digits, 0)]
        for (i in 1..6) sb.append(if (pattern[i - 1] == 'L') left[digitAt(digits, i)] else even[digitAt(digits, i)])
        sb.append("01010")
        for (i in 7..12) sb.append(right[digitAt(digits, i)])
        sb.append("101")
        return sb.toString()
    }

    /** Consecutive dark modules merged into one bar; a guard is never merged with a data bar beside it. */
    fun barsOf(modules: String): List<Bar> {
        val bars = ArrayList<Bar>()
        var i = 0
        while (i < modules.length) {
            if (modules[i] != '1') { i++; continue }
            val guard = isGuard(i)
            var end = i
            while (end < modules.length && modules[end] == '1' && isGuard(end) == guard) end++
            bars.add(Bar(i, end - i, guard))
            i = end
        }
        return bars
    }
}
