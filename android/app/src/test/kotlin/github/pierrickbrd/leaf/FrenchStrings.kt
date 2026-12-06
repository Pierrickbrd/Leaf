package github.pierrickbrd.leaf

import java.io.File
import java.util.Locale
import javax.xml.parsers.DocumentBuilderFactory
import org.junit.rules.ExternalResource

/**
 * The words in the unit tests are the French file that ships (`res/values/strings.xml`), read as
 * XML, with the ids of `R` mapped back to their names: what a test asserts is the sentence a person reads.
 */
object FrenchStrings : Strings.Source {
    private val strings = HashMap<String, String>()
    private val plurals = HashMap<String, Map<String, String>>()
    private val names = HashMap<Int, String>()

    init {
        val file = listOf("src/main/res/values/strings.xml", "app/src/main/res/values/strings.xml").map(::File).first { it.exists() }
        val doc = DocumentBuilderFactory.newInstance().newDocumentBuilder().parse(file)
        val s = doc.getElementsByTagName("string")
        for (i in 0 until s.length) strings[s.item(i).attributes.getNamedItem("name").nodeValue] = unescape(s.item(i).textContent)
        val p = doc.getElementsByTagName("plurals")
        for (i in 0 until p.length) {
            val items = p.item(i).childNodes
            val forms = HashMap<String, String>()
            for (j in 0 until items.length) {
                val n = items.item(j)
                if (n.nodeName == "item") forms[n.attributes.getNamedItem("quantity").nodeValue] = unescape(n.textContent)
            }
            plurals[p.item(i).attributes.getNamedItem("name").nodeValue] = forms
        }
        for (f in R.string::class.java.fields) names[f.getInt(null)] = f.name
        for (f in R.plurals::class.java.fields) names[f.getInt(null)] = f.name
    }

    private fun unescape(t: String) = t.replace("\\'", "'").replace("\\\"", "\"").replace("\\n", "\n").replace("%%", "%")

    override fun string(id: Int, args: Array<out Any>): String {
        val text = strings.getValue(names.getValue(id))
        return if (args.isEmpty()) text else String.format(locale, text, *args)
    }

    override fun plural(id: Int, count: Int, args: Array<out Any>): String {
        val forms = plurals.getValue(names.getValue(id))
        // French: 0 and 1 are « one ».
        val text = if (count <= 1) forms.getValue("one") else forms.getValue("other")
        return String.format(locale, text, *args)
    }

    override val locale: Locale = Locale.FRANCE
}

/** Installs the French words for the tests of a class. */
class French : ExternalResource() {
    override fun before() { Strings.use(FrenchStrings) }
}
