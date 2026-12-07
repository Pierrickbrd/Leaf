#include "SeriesCaptions.h"

#include "Elsewhere.h"
#include "Entries.h"
#include "Series.h"
#include "Words.h"

#include <QDebug>

SeriesCaptions *SeriesCaptions::create(QQmlEngine *engine, QJSEngine *)
{
    auto *entries = engine->singletonInstance<Entries *>(qmlTypeId("Leaf", 1, 0, "Entries"));
    if (!entries) {
        qWarning().noquote()
            << QStringLiteral("error resolving the Entries singleton — a series page will not "
                              "say why its list is empty");
    }
    auto *elsewhere =
        engine->singletonInstance<Elsewhere *>(qmlTypeId("Leaf", 1, 0, "Elsewhere"));
    if (!elsewhere) {
        qWarning().noquote()
            << QStringLiteral("error resolving the Elsewhere singleton — the universe block "
                              "will be drawn without its heading");
    }
    auto *series = engine->singletonInstance<Series *>(qmlTypeId("Leaf", 1, 0, "Series"));
    if (!series) {
        qWarning().noquote()
            << QStringLiteral("error resolving the Series singleton — the page will call "
                              "everything it holds a volume");
    }
    return new SeriesCaptions(entries, elsewhere, series);
}

SeriesCaptions::SeriesCaptions(Entries *entries, Elsewhere *elsewhere, Series *series,
                               QObject *parent)
    : QObject(parent)
    , m_entries(entries)
    , m_elsewhere(elsewhere)
    , m_series(series)
{
    if (m_series)
        connect(m_series, &Series::changed, this, &SeriesCaptions::changed);
    if (m_entries)
        connect(m_entries, &Entries::changed, this, &SeriesCaptions::changed);
    if (m_elsewhere)
        connect(m_elsewhere, &Elsewhere::changed, this, &SeriesCaptions::changed);
}

QString SeriesCaptions::sameWorkHeading() const
{
    return Words::sameWorkOtherwise();
}

QString SeriesCaptions::universeHeading() const
{
    return Words::inTheUniverse();
}

QString SeriesCaptions::outsideHeading() const
{
    return Words::outsideTheOrder();
}

QString SeriesCaptions::universeLine() const
{
    if (m_elsewhere == nullptr)
        return {};
    // A walked way names its own steps; counting series beside them would count something
    // else, so the count is there only when the block is the flat list.
    const bool walking = !m_elsewhere->chosenOrder().isEmpty();
    return Words::universeLine(m_elsewhere->universe(),
                               walking ? 0 : m_elsewhere->tileCount());
}

QString SeriesCaptions::outsideLine() const
{
    return m_elsewhere == nullptr ? QString()
                                  : Words::seriesCount(m_elsewhere->outsideCount());
}

QString SeriesCaptions::hereToo(const QString &detail) const
{
    return Words::hereToo(detail);
}

Words::Noun SeriesCaptions::noun() const
{
    return m_series ? Words::Noun(m_series->noun()) : Words::Noun::Volume;
}

QString SeriesCaptions::volumesTab() const
{
    return Words::tab(Words::Tab::Volumes, noun());
}

QString SeriesCaptions::descriptionTab() const
{
    return Words::tab(Words::Tab::Description);
}

QString SeriesCaptions::elsewhereTab() const
{
    return Words::tab(Words::Tab::Elsewhere);
}

QString SeriesCaptions::dotted(const QString &first, const QString &second) const
{
    return Words::dotted(first, second);
}

QString SeriesCaptions::neverRead() const
{
    return Words::neverRead();
}

QString SeriesCaptions::inThisLibrary() const
{
    return Words::inThisLibrary();
}

QString SeriesCaptions::volumesAxis() const
{
    return Words::volumesAxis(noun());
}

QString SeriesCaptions::asList() const
{
    return Words::viewAsList();
}

QString SeriesCaptions::asGrid() const
{
    return Words::viewAsGrid();
}

QString SeriesCaptions::nothingFound() const
{
    return narrowedToNothing() ? Words::noVolumeByThatName(noun()) : QString();
}

bool SeriesCaptions::narrowedToNothing() const
{
    return m_entries && m_entries->narrowedToNothing();
}
