#include "Resume.h"

#include "Words.h"

#include <QDebug>
#include <QJsonArray>
#include <QJsonValue>
#include <QUrlQuery>

#include <algorithm>

using namespace Qt::StringLiterals;

Resume *Resume::create(QQmlEngine *engine, QJSEngine *)
{
    auto *server = engine->singletonInstance<Server *>(qmlTypeId("Leaf", 1, 0, "Server"));
    if (!server) {
        qWarning().noquote()
            << QStringLiteral("error resolving the Server singleton — the resume band will "
                              "stay empty");
    }
    return new Resume(server);
}

Resume::Resume(Server *server, QObject *parent)
    : QObject(parent)
    , m_server(server)
{
    m_watch.setInterval(30 * 1000);
    connect(&m_watch, &QTimer::timeout, this, &Resume::reload);
}

void Resume::setWatching(bool on)
{
    if (on == m_watch.isActive())
        return;
    if (on)
        m_watch.start();
    else
        m_watch.stop();
    emit watchingChanged();
}

QString Resume::seriesId() const
{
    return m_card ? m_card->seriesId : QString();
}

QString Resume::seriesName() const
{
    return m_card ? m_card->seriesName : QString();
}

QString Resume::entryId() const
{
    return m_card ? m_card->entryId : QString();
}

QString Resume::cover() const
{
    if (!m_card || !m_server)
        return {};
    // The entry's own cover, not the series'. A series' cover is its first volume's, so a
    // band offering tome 12 would show tome 1 — the one picture that says "you are not where
    // you think you are".
    return m_server->address() + u"/entries/"_s + m_card->entryId + u"/cover"_s;
}

namespace {

/// The page as a person counts it. The server records the index, from nought, and the reader
/// shows it from one: closed on « 48 / 190 » in the test of 22/10/2026, the band said
/// « Page 47/190 » of the same page.
std::optional<int> shown(std::optional<int> recorded)
{
    return recorded ? std::optional<int>(*recorded + 1) : std::nullopt;
}

/// A webtoon is read without pages, so the band names none; a volume not yet opened has no page
/// either — « Page 1/5 » on a volume nobody started was the band lying by its default.
bool pageless(const Api::UpNext &card)
{
    return card.medium == Api::Medium::Webtoon;
}

bool notStarted(const Api::UpNext &card)
{
    return card.reason == Api::UpNext::Reason::NextUp;
}

/// « 30 % » for a webtoon read that far: its tile says the same, and no page.
QString percentOf(const Api::UpNext &card)
{
    if (!pageless(card) || notStarted(card) || !card.page || *card.page <= 0 || card.pageCount <= 0)
        return {};
    return Words::percentRead(qreal(*card.page) / qreal(card.pageCount));
}

} // namespace

QString Resume::where() const
{
    if (!m_card)
        return {};
    const std::optional<QString> chapter =
        m_card->chapterLabel ? std::optional<QString>(Words::chapterName(
                                   *m_card->chapterLabel, m_card->chapterTitle.value_or(QString())))
                             : std::nullopt;
    return Words::where(m_card->entryKind, m_card->entryNumber,
                        pageless(*m_card) || notStarted(*m_card) ? std::nullopt : shown(m_card->page),
                        m_card->pageCount, chapter, notStarted(*m_card), percentOf(*m_card));
}

QString Resume::whereShort() const
{
    if (!m_card)
        return {};
    return Words::whereShort(m_card->entryKind, m_card->entryNumber,
                             pageless(*m_card) || notStarted(*m_card) ? std::nullopt : shown(m_card->page),
                             m_card->pageCount, notStarted(*m_card), percentOf(*m_card));
}

QString Resume::action() const
{
    return m_card ? Words::resumeAction(m_card->reason) : QString();
}

bool Resume::hasProgress() const
{
    return m_card && !pageless(*m_card) && !notStarted(*m_card) && m_card->page.has_value() &&
           m_card->pageCount > 0;
}

qreal Resume::progress() const
{
    if (!hasProgress())
        return 0.0;
    return std::clamp(qreal(*m_card->page) / qreal(m_card->pageCount), qreal(0), qreal(1));
}

void Resume::forget()
{
    // The generation moves, so an answer still on the wire for the profile being left is
    // dropped rather than landing on the next one's band.
    ++m_generation;
    m_trouble.clear();
    m_loading = false;
    if (!m_card.has_value()) {
        emit changed();
        return;
    }
    m_card.reset();
    emit changed();
}

void Resume::reload()
{
    ++m_generation;
    m_trouble.clear();

    if (!m_server) {
        m_loading = false;
        m_trouble = Words::notSetUp(Words::Asking::Resume);
        emit changed();
        return;
    }

    m_loading = true;
    // Nothing is cleared here, which `Series::reload` and `Entries::reload` both say of
    // themselves and this one did not. Emptied at the moment of asking, the band went to
    // nothing and its height with it, so everything under it jumped up and came back down
    // when the answer landed — a sursaut on every volume marked read, for an answer that
    // almost always says the same thing it said before. What is on screen stays until there
    // is something to put in its place.
    emit changed();

    QUrlQuery query;
    query.addQueryItem(u"limit"_s, u"1"_s);
    const int mine = m_generation;
    m_server->get(u"/next"_s, query, this, [this, mine](const Server::Answer &answer) {
        if (mine == m_generation)
            took(answer);
    });
}

void Resume::took(const Server::Answer &answer)
{
    m_loading = false;

    if (!answer.went()) {
        m_trouble = answer.trouble;
        emit changed();
        return;
    }

    if (!answer.body.isArray()) {
        m_trouble = QStringLiteral("upNext: expected an array");
        emit changed();
        return;
    }

    const QJsonArray offered = answer.body.array();
    if (offered.isEmpty()) {
        // Nothing left to resume, which is an answer rather than an absence — so this is the
        // one place the card goes. It used to be cleared before the question went out, which
        // is why it had nothing to do here.
        m_card.reset();
        m_trouble.clear();
        emit changed();
        return;
    }
    if (!offered.first().isObject()) {
        m_trouble = QStringLiteral("upNext[0]: expected an object");
        emit changed();
        return;
    }

    const Api::Read<Api::UpNext> read = Api::upNext(offered.first().toObject());
    if (!read.ok()) {
        m_trouble = read.trouble;
        emit changed();
        return;
    }

    m_card = *read.value;
    m_trouble.clear();
    emit changed();
}
