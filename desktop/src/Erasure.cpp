#include "Erasure.h"

#include "Words.h"

#include <QDebug>
#include <QJsonArray>
#include <QTimer>
#include <QUrlQuery>

#include <algorithm>
#include <utility>

using namespace Qt::StringLiterals;

namespace {

/// Every match, which the contract spells `0`. A deletion that announced twenty-nine files
/// and took thirty would be the worst kind of wrong on the one screen that cannot be undone.
constexpr const char *Everything = "0";

} // namespace

Erasure *Erasure::create(QQmlEngine *engine, QJSEngine *)
{
    auto *server = engine->singletonInstance<Server *>(qmlTypeId("Leaf", 1, 0, "Server"));
    if (!server) {
        qWarning().noquote()
            << QStringLiteral("error resolving the Server singleton — nothing will be "
                              "deleted, which is the safe way for this to fail");
    }
    return new Erasure(server);
}

Erasure::Erasure(Server *server, QObject *parent)
    : QObject(parent)
    , m_server(server)
{
}

QString Erasure::cancelLabel() const
{
    return Words::cancel();
}

QString Erasure::eraseLabel() const
{
    return Words::eraseButton();
}

namespace {

/// What a list of files is: all volumes, all chapters, or a mixture — see `Words::entriesOf`.
Words::Entries kindOf(const QList<Api::Entry> &files, const QString &without = {})
{
    qint64 volumes = 0;
    qint64 chapters = 0;
    for (const Api::Entry &one : files) {
        if (one.id == without)
            continue;
        ++(one.kind == Api::Entry::Kind::Chapter ? chapters : volumes);
    }
    return Words::entriesOf(volumes, chapters);
}

/// An edition read out of an answer, or nothing and the reason in `trouble`.
std::optional<Api::Series> seriesIn(const Server::Answer &answer, QString &trouble)
{
    if (!answer.went()) {
        trouble = answer.trouble;
        return std::nullopt;
    }
    if (!answer.body.isObject()) {
        trouble = Words::unreadableAnswer();
        return std::nullopt;
    }
    const Api::Read<Api::Series> read = Api::series(answer.body.object());
    if (!read.ok()) {
        trouble = read.trouble;
        return std::nullopt;
    }
    return read.value;
}

/// The file this is about, and nothing when the list does not hold it.
const Api::Entry *theEntry(const QList<Api::Entry> &files, const QString &entryId)
{
    const auto found = std::ranges::find(files, entryId, &Api::Entry::id);
    return found == files.cend() ? nullptr : std::to_address(found);
}

/// The two shapes of the same question, kept apart: a whole edition and one file of it say
/// different things, and one function saying both was one nobody could read.
QVariantMap saidOfEdition(const Api::Series &one, const QList<Api::Entry> &files,
                          const QList<Api::Series> &siblings, const QString &seriesId)
{
    QVariantMap lines;
    qint64 bytes = 0;
    for (const Api::Entry &file : files)
        bytes += file.size;
    lines.insert(u"question"_s, Words::eraseSeriesQuestion(one.name));
    lines.insert(u"what"_s,
                 Words::whatAWholeEditionTakes(int(files.size()), bytes, one.holding.readEntries,
                                               one.holding.partRead > 0,
                                               one.holding.readEntries + 1,
                                               Words::nounOf(kindOf(files), one.medium)));
    lines.insert(u"warning"_s, Words::noTrash(true));
    lines.insert(u"confirm"_s, Words::typeToConfirm(Words::eraseButton()));

    // Named only when there is one. « Supprimer Elfes » is ambiguous the day two editions
    // carry that name, and that is exactly the day nobody may be wrong.
    if (const auto other = std::ranges::find_if(siblings,
                                                [&seriesId](const Api::Series &sibling) {
                                                    return sibling.id != seriesId;
                                                });
        other != siblings.cend()) {
        lines.insert(u"untouched"_s,
                     Words::otherEditionUntouched(other->edition.value_or(other->work)));
    }
    return lines;
}

QVariantMap saidOfFile(const Api::Series &edition, const QList<Api::Entry> &files,
                       const QString &entryId)
{
    QVariantMap lines;
    const Api::Entry *one = theEntry(files, entryId);
    if (one == nullptr)
        return lines;

    const double number = one->number.value_or(0);
    lines.insert(u"question"_s,
                 Words::eraseEntryQuestion(number, Words::nounOf(one->kind, edition.medium)));
    lines.insert(u"what"_s,
                 Words::whatGoes(one->title.value_or(QString()), one->pageCount, one->size));
    lines.insert(u"file"_s, Words::whichFile(one->file));
    lines.insert(u"warning"_s, Words::noTrash(false));

    // Where it falls decides what is left behind, and the sentence follows the server's own
    // answer to the same question: a hole is reported only between the lowest and the highest
    // volume held, so erasing an end moves the end rather than leaving a gap.
    bool below = false;
    bool above = false;
    std::optional<double> nextHeld;
    for (const Api::Entry &file : files) {
        if (file.id == entryId || !file.number.has_value())
            continue;
        below = below || *file.number < number;
        if (*file.number > number) {
            above = true;
            if (!nextHeld.has_value() || *file.number < *nextHeld)
                nextHeld = file.number;
        }
    }
    lines.insert(u"leaves"_s,
                 Words::whatWouldRemain(int(files.size()) - 1, edition.medium, number,
                                        below && above, nextHeld, kindOf(files, entryId)));
    return lines;
}

/// A selection: what it holds and what that weighs. Only an edition is waited for, so the
/// noun of a shelf's question is a series, and of an edition's the kind of its files.
QVariantMap saidOfMany(const QList<ErasureTarget> &targets, bool editions, Words::Entries kind,
                       const std::optional<Api::Series> &edition)
{
    QVariantMap lines;
    if (targets.isEmpty())
        return lines;
    int files = 0;
    qint64 bytes = 0;
    for (const auto &one : targets) {
        files += one.files;
        bytes += one.bytes;
    }
    const auto count = int(targets.size());
    if (editions) {
        lines.insert(u"question"_s, Words::eraseSeveralSeriesQuestion(count));
    } else {
        const std::optional<Api::Medium> medium = edition ? edition->medium : std::nullopt;
        lines.insert(u"question"_s,
                     Words::eraseSeveralEntriesQuestion(count, Words::nounOf(kind, medium)));
    }
    lines.insert(u"what"_s, Words::whatSeveralTake(files, bytes));
    lines.insert(u"warning"_s, Words::noTrash(true));
    lines.insert(u"confirm"_s, Words::typeToConfirm(Words::eraseButton()));
    return lines;
}

} // namespace

QVariantMap Erasure::said() const
{
    if (m_many)
        return saidOfMany(m_targets, m_seriesId.isEmpty(), m_kind, m_one);
    if (!m_one.has_value())
        return {};
    return whole() ? saidOfEdition(*m_one, m_files, m_siblings, m_seriesId)
                   : saidOfFile(*m_one, m_files, m_entryId);
}

bool Erasure::ready() const
{
    if (m_many)
        // `m_trouble` is not asked here: after a partial refusal it names what stayed, and the
        // question about what is left must be askable again (a button and an Enter that stayed
        // dead after « 2 would not go » made the retry the dialog promised impossible).
        // What blocks is a question that was read wrongly, `m_unsure`.
        return !loading() && !m_going && !m_unsure && !m_targets.isEmpty()
               && m_written == Words::eraseButton();
    if (loading() || m_going || !m_one.has_value())
        return false;
    if (!whole())
        return theEntry(m_files, m_entryId) != nullptr;
    // A list of files that did not come, or one that came short, makes « 0 fichier » or
    // « 29 fichiers » for thirty: a number said to somebody about to type the word under it.
    if (m_unsure)
        return false;
    // The word, typed. The only protection that works against a gesture made by reflex, and
    // it is compared as it was written. It is « Supprimer » and not the edition's name: a
    // name of forty characters is typed once and then pasted, which protects nothing.
    return m_written == Words::eraseButton();
}

void Erasure::aboutEntry(const QString &entryId, const QString &seriesId)
{
    ask(seriesId);
    m_entryId = entryId;
    emit changed();
}

void Erasure::aboutSeries(const QString &seriesId)
{
    ask(seriesId);
    emit changed();
}

void Erasure::begin(const QString &seriesId)
{
    ++m_generation;
    m_many = false;
    m_targets.clear();
    m_refused.clear();
    m_answers = 0;
    m_kind = Words::Entries::Volumes;
    m_seriesId = seriesId;
    m_entryId.clear();
    m_one.reset();
    m_files.clear();
    m_siblings.clear();
    m_written.clear();
    m_trouble.clear();
    m_unsure = false;
    m_going = false;
    m_pending = 0;
    m_asking = true;
}

void Erasure::ask(const QString &seriesId)
{
    begin(seriesId);

    if (seriesId.isEmpty() || m_server == nullptr) {
        m_trouble = Words::nothingToErase();
        return;
    }

    const int mine = m_generation;
    m_pending = 2;
    m_server->get(u"/series/"_s + Server::segment(seriesId), this, [this, mine](const Server::Answer &answer) {
        if (mine == m_generation)
            tookSeries(answer);
    });
    m_server->get(u"/series/"_s + Server::segment(seriesId) + u"/entries"_s, this,
                  [this, mine](const Server::Answer &answer) {
        if (mine == m_generation)
            tookEntries(answer);
    });
}

/// The files of the one series asked about. A file that does not read is counted as unsure and
/// not as missing: counted as missing, it would be deleted without being counted.
void Erasure::tookEntries(const Server::Answer &answer)
{
    --m_pending;
    if (!answer.went() || !answer.body.isArray()) {
        m_trouble = answer.went() ? Words::unreadableAnswer() : answer.trouble;
        m_unsure = true;
        emit changed();
        return;
    }
    for (const QJsonValue &one : answer.body.array()) {
        const Api::Read<Api::Entry> read = Api::entry(one.toObject());
        if (read.ok()) {
            m_files.append(*read.value);
            continue;
        }
        m_unsure = true;
        if (m_trouble.isEmpty())
            m_trouble = read.trouble;
    }
    emit changed();
}

void Erasure::aboutMany(const QStringList &ids, const QString &seriesId)
{
    begin(seriesId);
    m_many = true;
    if (ids.isEmpty() || m_server == nullptr) {
        m_trouble = Words::nothingToErase();
        emit changed();
        return;
    }

    const int mine = m_generation;
    if (seriesId.isEmpty()) {
        // Editions: each is read for its name and how many files it holds.
        m_pending = int(ids.size());
        for (const QString &id : ids) {
            m_server->get(u"/series/"_s + Server::segment(id), this, [this, mine, id](const Server::Answer &answer) {
                if (mine == m_generation)
                    tookManySeries(answer, id);
            });
        }
    } else {
        // Files of one edition: the edition for the noun, the list for what each weighs.
        m_pending = 2;
        m_server->get(u"/series/"_s + Server::segment(seriesId), this, [this, mine](const Server::Answer &answer) {
            if (mine == m_generation)
                tookManySeries(answer, QString());
        });
        m_server->get(u"/series/"_s + Server::segment(seriesId) + u"/entries"_s, this,
                      [this, mine, ids](const Server::Answer &answer) {
            if (mine == m_generation)
                tookManyEntries(answer, ids);
        });
    }
    emit changed();
}

void Erasure::tookManySeries(const Server::Answer &answer, const QString &id)
{
    --m_pending;
    const auto read = seriesIn(answer, m_trouble);
    if (!read)
        m_unsure = true;
    if (read && id.isEmpty()) {
        m_one = read;
    } else if (read) {
        // The files an edition holds are its entries; its chapters are inside them, and
        // counting them too said 270 files for thirty volumes (seen on the real shelf).
        m_targets.append({id, QString(), read->counts.entries, 0});
    }
    emit changed();
}

void Erasure::tookManyEntries(const Server::Answer &answer, const QStringList &ids)
{
    --m_pending;
    if (!answer.went() || !answer.body.isArray()) {
        m_trouble = answer.went() ? Words::unreadableAnswer() : answer.trouble;
        m_unsure = true;
        emit changed();
        return;
    }
    qint64 volumes = 0;
    qint64 chapters = 0;
    for (const QJsonValue &one : answer.body.array()) {
        const Api::Read<Api::Entry> read = Api::entry(one.toObject());
        if (!read.ok()) {
            m_unsure = true;
            if (m_trouble.isEmpty())
                m_trouble = read.trouble;
            continue;
        }
        if (!ids.contains(read.value->id))
            continue;
        m_targets.append({m_seriesId, read.value->id, 1, read.value->size});
        ++(read.value->kind == Api::Entry::Kind::Chapter ? chapters : volumes);
    }
    m_kind = Words::entriesOf(volumes, chapters);
    // A pick the edition no longer holds is a question about nothing, and said so rather
    // than asked as « Supprimer 0 tome ? ».
    if (m_targets.isEmpty())
        m_trouble = Words::nothingToErase();
    emit changed();
}

void Erasure::tookSeries(const Server::Answer &answer)
{
    --m_pending;
    m_one = seriesIn(answer, m_trouble);
    emit changed();
    if (!m_one)
        return;

    // The other editions of the same *work*, which is a question that cannot be asked before
    // this answer: the work is what the two editions share and the series is what tells them
    // apart. It is one sentence of the modal, and that sentence is the difference between
    // deleting the edition somebody meant and the other one of the same name.
    if (!whole())
        return;
    ++m_pending;
    const int mine = m_generation;
    QUrlQuery query;
    query.addQueryItem(u"work"_s, m_one->workId);
    query.addQueryItem(u"size"_s, QString::fromUtf8(Everything));
    m_server->get(u"/series"_s, query, this, [this, mine](const Server::Answer &siblings) {
        if (mine != m_generation)
            return;
        --m_pending;
        // A refusal here costs one sentence and not the confirmation: what it names is what is
        // *not* being deleted, and its absence hides nothing about what is.
        if (siblings.went() && siblings.body.isObject()) {
            if (const Api::Read<Api::Page> read = Api::page(siblings.body.object()); read.ok())
                m_siblings = read.value->items;
        }
        emit changed();
    });
}

void Erasure::typed(const QString &what)
{
    if (what == m_written)
        return;
    m_written = what;
    emit changed();
}

void Erasure::go()
{
    // Checked here and not only drawn: a dead button is one way in, and an invokable is
    // another. The one screen that unmakes files says no twice.
    if (!ready())
        return;

    m_going = true;
    m_trouble.clear();
    const int mine = m_generation;

    if (m_many) {
        m_refused.clear();
        m_answers = int(m_targets.size());
        emit changed();
        // A copy: the answers remove from the list as they come.
        const QList<Target> all = m_targets;
        for (const Target &one : all) {
            const QString path = one.entry.isEmpty() ? u"/series/"_s + Server::segment(one.series)
                                                     : u"/entries/"_s + Server::segment(one.entry);
            m_server->remove(path, this, [this, mine, one](const Server::Answer &answer) {
                if (mine == m_generation)
                    tookManyErasure(answer, one.series, one.entry);
            });
        }
        return;
    }

    emit changed();
    const QString path = whole() ? u"/series/"_s + Server::segment(m_seriesId)
                                 : u"/entries/"_s + Server::segment(m_entryId);
    m_server->remove(path, this, [this, mine](const Server::Answer &answer) {
        if (mine == m_generation)
            tookErasure(answer);
    });
}

void Erasure::tookManyErasure(const Server::Answer &answer, const QString &series,
                              const QString &entry)
{
    --m_answers;
    QString trouble;
    const Api::Read<Api::Erased> gone = answer.went() && answer.body.isObject()
                                            ? Api::erased(answer.body.object())
                                            : Api::Read<Api::Erased>{};
    if (!answer.went())
        trouble = answer.trouble;
    else if (!answer.body.isObject())
        trouble = Words::unreadableAnswer();
    else if (!gone.ok())
        trouble = gone.trouble;
    else if (!gone.value->refused.isEmpty())
        m_refused.append(gone.value->refused);

    // What went is forgotten now, so that a second « Supprimer » after a refusal asks only
    // about what is still there — and is said to the shelf with the rest, below.
    if (trouble.isEmpty() && gone.ok() && gone.value->refused.isEmpty()) {
        m_targets.removeIf([&series, &entry](const Target &one) {
            return one.series == series && one.entry == entry;
        });
        m_toSay.append({series, entry});
    } else if (m_trouble.isEmpty()) {
        m_trouble = trouble.isEmpty() ? Words::wouldNotGo(m_refused) : trouble;
    }
    if (m_answers > 0) {
        emit changed();
        return;
    }

    m_going = false;
    if (!m_targets.isEmpty()) {
        // Some did not go: the question stays, and names them.
        if (!m_refused.isEmpty())
            m_trouble = Words::wouldNotGo(m_refused);
        emit changed();
        // What did go is told once the modal has gone, or now when none is drawn.
        if (!m_onScreen) {
            for (const Gone &one : std::exchange(m_toSay, {}))
                emit erased(one.series, one.entry);
        }
        return;
    }
    dismiss();
    if (!m_onScreen) {
        for (const Gone &one : std::exchange(m_toSay, {}))
            emit erased(one.series, one.entry);
    }
}

void Erasure::tookErasure(const Server::Answer &answer)
{
    m_going = false;
    if (!answer.went() || !answer.body.isObject()) {
        m_trouble = answer.went() ? Words::unreadableAnswer() : answer.trouble;
        emit changed();
        return;
    }

    const Api::Read<Api::Erased> gone = Api::erased(answer.body.object());
    if (!gone.ok()) {
        m_trouble = gone.trouble;
        emit changed();
        return;
    }
    // A file that would not go keeps its row and keeps the edition alive with it, so the
    // modal stays up and names them rather than closing on a job half done.
    if (!gone.value->refused.isEmpty()) {
        m_trouble = Words::wouldNotGo(gone.value->refused);
        emit changed();
        return;
    }

    const QString series = m_seriesId;
    const QString entry = m_entryId;
    dismiss();
    // Said once the modal is gone, and a beat after: the shelf's tile leaves in front of the
    // reader, and one that started under the window that had just closed was a tile nobody
    // saw start. Said at once when no modal is drawn — a deletion made without one.
    if (m_onScreen)
        m_toSay.append({series, entry});
    else
        emit erased(series, entry);
}

void Erasure::drawn(bool now)
{
    if (m_onScreen == now)
        return;
    m_onScreen = now;
    emit onScreenChanged();
    if (now || m_toSay.isEmpty())
        return;
    const QList<Gone> gone = std::exchange(m_toSay, {});
    QTimer::singleShot(Erasure::BeatAfterTheModal, this, [this, gone] {
        for (const Gone &one : gone)
            emit erased(one.series, one.entry);
    });
}

void Erasure::dismiss()
{
    ++m_generation;
    m_asking = false;
    m_going = false;
    m_pending = 0;
    m_entryId.clear();
    m_one.reset();
    m_files.clear();
    m_siblings.clear();
    m_written.clear();
    m_trouble.clear();
    m_unsure = false;
    m_many = false;
    m_targets.clear();
    m_refused.clear();
    emit changed();
}
