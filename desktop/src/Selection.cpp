#include "Selection.h"

#include "Words.h"

#include <algorithm>

QString Selection::label() const
{
    // Volumes, albums and chapters picked together are « éléments »: no one of the three words
    // is true of all of them.
    Words::Noun noun = Words::Noun::Volume;
    if (!m_nouns.isEmpty()) {
        const auto values = m_nouns.values();
        const bool alike = std::ranges::all_of(values, [&](int one) { return one == values.first(); });
        noun = alike ? Words::Noun(values.first()) : Words::Noun::Item;
    }
    return Words::selectionCount(count(), !m_seriesId.isEmpty(), noun);
}

QString Selection::readWord() const
{
    return Words::markSelection(true);
}

QString Selection::unreadWord() const
{
    return Words::markSelection(false);
}

QString Selection::clearWord() const
{
    return Words::clearSelection();
}

QString Selection::exportWord() const
{
    return Words::command(Words::Command::Export);
}

QString Selection::eraseWord() const
{
    return Words::eraseSelection();
}

void Selection::toggle(const QString &id, const QString &seriesId, int noun)
{
    if (id.isEmpty())
        return;
    // Another kind, or another edition's volumes: what was picked cannot share a command
    // with this one, and keeping it would mark volumes nobody can see any more.
    if (!m_ids.isEmpty() && seriesId != m_seriesId) {
        m_ids.clear();
        m_nouns.clear();
    }
    m_seriesId = seriesId;
    if (m_ids.removeOne(id)) {
        m_nouns.remove(id);
    } else {
        m_ids.append(id);
        m_nouns.insert(id, noun);
    }
    emit changed();
}

void Selection::clear()
{
    if (m_ids.isEmpty())
        return;
    m_ids.clear();
    m_nouns.clear();
    m_seriesId.clear();
    emit changed();
}
