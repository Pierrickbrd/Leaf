package github.pierrickbrd.leaf

/**
 * What a series holds, in the word that is true of it: a series of chapters has chapters, not
 * volumes, a BD has albums, and one that holds both has « éléments ». The same rule as the
 * desktop's, from the same counts: `owned` is the volumes it holds, the rest of its entries are chapters.
 */
enum class Noun {
    Volume, Chapter, Album, Item;

    companion object {
        fun of(entries: Int, owned: Int, medium: String?): Noun {
            val album = if (medium == "bd") Album else Volume
            // Nothing counted says nothing of the kind: the usual word, not the generic one.
            if (entries <= 0) return album
            val chapters = maxOf(0, entries - owned)
            return when {
                chapters > 0 && owned <= 0 -> Chapter
                owned > 0 && chapters <= 0 -> album
                else -> Item
            }
        }
    }

    /** « 12 tomes », « 1 chapitre ». */
    fun counted(count: Int): String = Strings.plural(
        when (this) { Volume -> R.plurals.noun_volume; Chapter -> R.plurals.noun_chapter; Album -> R.plurals.noun_album; Item -> R.plurals.noun_item },
        count,
    )

    /** The first tab of a series page. */
    val tab: String get() = Strings.get(
        when (this) { Volume -> R.string.tab_volume; Chapter -> R.string.tab_chapter; Album -> R.string.tab_album; Item -> R.string.tab_item },
    )

    /** « 3 tomes lus sur 12 »: how much of what a series holds has been read. */
    fun readOf(read: Int, total: Int): String =
        if (read == 0) Strings.get(R.string.series_not_started)
        else Strings.fmt(
            R.string.of_total,
            Strings.plural(
                when (this) { Volume -> R.plurals.read_volume; Chapter -> R.plurals.read_chapter; Album -> R.plurals.read_album; Item -> R.plurals.read_item },
                read,
            ),
            total,
        )
}
