#include "Profiles.h"

#include "KeyShapes.h"
#include "Words.h"

#include <QDebug>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSysInfo>

#include <utility>
#include <QUrl>

using namespace Qt::StringLiterals;

namespace {

QString spell(Api::Kind kind)
{
    using enum Api::Kind;
    switch (kind) {
    case Principal:
        return u"principal"_s;
    case Reader:
        return u"reader"_s;
    case Restricted:
        return u"restricted"_s;
    case Other:
        break;
    }
    return u"other"_s;
}

/// A restricted profile, or one this client cannot name. Judged here and not by the rights
/// the server sent: an unfamiliar kind arrives with whatever rights its author gave it, and
/// the least is what an unknown profile gets.
bool narrow(const Api::Profile &profile)
{
    return profile.kind == Api::Kind::Restricted || profile.kind == Api::Kind::Other;
}

/// The first letter of the name, upper-cased — a code point and not a `QChar`, so that a name
/// opening on a letter outside the basic plane is not cut in the middle of it.
QString initialOf(const QString &name)
{
    if (name.isEmpty())
        return {};
    const char32_t first = name.toUcs4().constFirst();
    return QString::fromUcs4(&first, 1).toUpper();
}

QVariantMap shown(const Api::Profile &profile, bool current)
{
    return {{u"id"_s, profile.id},
            {u"name"_s, profile.name},
            {u"initial"_s, initialOf(profile.name)},
            {u"color"_s, profile.color},
            {u"kind"_s, spell(profile.kind)},
            {u"note"_s, Words::profileNote(profile.kind, profile.maxAge)},
            {u"current"_s, current},
            {u"maxAge"_s, profile.maxAge.value_or(0)},
            {u"born"_s, profile.born.value_or(QString())},
            {u"rights"_s,
             QVariantMap{{u"import"_s, !narrow(profile) && profile.rights.imports},
                         {u"edit"_s, !narrow(profile) && profile.rights.edit},
                         {u"erase"_s, !narrow(profile) && profile.rights.erase}}}};
}

/// What a screen holds, as the contract spells it: the right to delete is `delete` on the
/// wire and `erase` here, because `delete` is a keyword the QML side would also trip on.
QJsonObject bodyOf(const QVariantMap &from)
{
    QJsonObject body = QJsonObject::fromVariantMap(from);
    if (from.contains(u"rights"_s)) {
        const QVariantMap rights = from.value(u"rights"_s).toMap();
        QJsonObject sent;
        for (const QString &key : {u"import"_s, u"edit"_s})
            if (rights.contains(key))
                sent.insert(key, rights.value(key).toBool());
        if (rights.contains(u"erase"_s))
            sent.insert(u"delete"_s, rights.value(u"erase"_s).toBool());
        body.insert(u"rights"_s, sent);
    }
    return body;
}

QString at(const QString &root, const QString &id)
{
    return root + Server::segment(id);
}

} // namespace

Profiles *Profiles::create(QQmlEngine *engine, QJSEngine *)
{
    auto *server = engine->singletonInstance<Server *>(qmlTypeId("Leaf", 1, 0, "Server"));
    if (!server) {
        qWarning().noquote()
            << QStringLiteral("error resolving the Server singleton — nobody will be asked "
                              "who reads");
    }
    return new Profiles(server);
}

ProfilesSeating::ProfilesSeating(Server *server, QObject *parent)
    : ProfilesWords(parent)
    , m_server(server)
{
    if (!m_server)
        return;
    connect(m_server, &Server::mustChoose, this, [this] {
        m_mustChoose = true;
        emit changed();
    });
}

const Api::Profile *ProfilesSeating::current() const
{
    // A device that must choose or is held sits on the principal only to hold its key. Read
    // as the principal, it went to a protected principal without the code, and the server's
    // refusal had no window to be said in: touching the tile did nothing at all.
    if (choosing() || held())
        return nullptr;
    for (const Api::Profile &one : m_seating.profiles)
        if (one.id == m_seating.active)
            return &one;
    return nullptr;
}

QVariantList ProfilesSeating::list() const
{
    const Api::Profile *it = current();
    QVariantList all;
    for (const Api::Profile &one : m_seating.profiles)
        all.append(shown(one, &one == it));
    return all;
}

QVariantMap ProfilesSeating::active() const
{
    const Api::Profile *it = current();
    return it ? shown(*it, true) : QVariantMap();
}

bool ProfilesSeating::isPrincipal() const
{
    const Api::Profile *it = current();
    return it && it->kind == Api::Kind::Principal;
}

bool ProfilesSeating::isRestricted() const
{
    const Api::Profile *it = current();
    return it && narrow(*it);
}

// Nothing is claimed before the server has said who is seated: no rights, and not « restricted »
// either, because nothing is known to restrict.
bool ProfilesSeating::canImport() const
{
    const Api::Profile *it = current();
    return it && !narrow(*it) && it->rights.imports;
}

bool ProfilesSeating::canEdit() const
{
    const Api::Profile *it = current();
    return it && !narrow(*it) && it->rights.edit;
}

bool ProfilesSeating::canErase() const
{
    const Api::Profile *it = current();
    return it && !narrow(*it) && it->rights.erase;
}

bool ProfilesSeating::canExport() const
{
    const Api::Profile *it = current();
    return it && !narrow(*it);
}

bool ProfilesSeating::asksWhoReads() const
{
    return choosing() || held() || (several() && !m_seating.kept && !isRestricted());
}

QVariantMap ProfilesWords::words() const
{
    using KeyShapes::key;
    using KeyShapes::sign;
    using Words::AppShortcut;
    using Words::KeyName;
    const QVariantMap or_ = sign(Words::shortcutOr());
    const auto line = [](AppShortcut which, const QVariantList &keys) -> QVariant {
        return QVariantMap{{u"what"_s, Words::appShortcut(which)}, {u"keys"_s, keys}};
    };
    const QVariantList shortcuts{
        line(AppShortcut::Search, {key(KeyName::Slash)}),
        line(AppShortcut::Back, {key(KeyName::Escape)}),
        line(AppShortcut::Move, {key(u"tabler-arrow-left"_s), key(u"tabler-arrow-up"_s),
                                 key(u"tabler-arrow-right"_s), key(u"tabler-arrow-down"_s), or_,
                                 key(KeyName::Tab)}),
        line(AppShortcut::Activate, {key(KeyName::Enter)}),
        line(AppShortcut::SeriesMenu, {key(KeyName::Menu), or_, key(KeyName::Shift),
                                       sign(Words::shortcutAnd()), key(KeyName::F10)}),
        line(AppShortcut::ReaderKeys, {key(KeyName::Question), or_, key(KeyName::F1)}),
    };
    QVariantList client;
    const auto fact = [](Words::AboutFact which, const QString &value) -> QVariant {
        return QVariantMap{{u"label"_s, Words::aboutFact(which)}, {u"value"_s, value}};
    };
    client.append(fact(Words::AboutFact::Qt, QString::fromUtf8(qVersion())));
    client.append(fact(Words::AboutFact::System, QSysInfo::prettyProductName()));
    using Words::AboutFact;
    const QVariantMap labels{{u"version"_s, Words::aboutFact(AboutFact::Version)},
                             {u"device"_s, Words::aboutFact(AboutFact::Device)},
                             {u"state"_s, Words::aboutFact(AboutFact::State)},
                             {u"access"_s, Words::aboutFact(AboutFact::Access)},
                             {u"api"_s, Words::aboutFact(AboutFact::Api)},
                             {u"format"_s, Words::aboutFact(AboutFact::Format)},
                             {u"serverVersion"_s, Words::aboutFact(AboutFact::ServerVersion)},
                             {u"update"_s, Words::aboutFact(AboutFact::Update)}};
    return {{u"whoReads"_s, Words::whoReads()},
            {u"wrongCode"_s, Words::wrongCode()},
            {u"cancel"_s, Words::cancel()},
            {u"serverUpdateHow"_s, Words::serverUpdateHow()},
            {u"thisDevice"_s, Words::thisDevice()},
            {u"addOne"_s, Words::addOne()},
            {u"keepOnThisDevice"_s, Words::keepOnThisDevice()},
            {u"manageProfiles"_s, Words::manageProfiles()},
            {u"switchNeedsCode"_s, Words::switchNeedsCode()},
            {u"backToShelf"_s, Words::backToShelf()},
            {u"closeWhoReads"_s, Words::closeWhoReads()},
            {u"leaveNeedsCode"_s, Words::leaveNeedsCode()},
            {u"enterCode"_s, Words::enterCode()},
            {u"addAProfile"_s, Words::addAProfile()},
            {u"addNeedsCode"_s, Words::addNeedsCode()},
            {u"forgotCode"_s, Words::forgotCode()},
            {u"resetCodeCommand"_s, Words::resetCodeCommand()},
            {u"back"_s, Words::back()},
            {u"confirm"_s, Words::confirm()},
            {u"newProfile"_s, Words::newProfile()},
            {u"yourProfile"_s, Words::yourProfile()},
            {u"profileName"_s, Words::profileName()},
            {u"profileColour"_s, Words::profileColour()},
            {u"takenColourNote"_s, Words::takenColourNote()},
            {u"whatItMayDo"_s, Words::whatItMayDo()},
            {u"readerRole"_s, Words::readerRole()},
            {u"restrictedRole"_s, Words::restrictedRole()},
            {u"mayImport"_s, Words::mayImport()},
            {u"mayEdit"_s, Words::mayEdit()},
            {u"mayErase"_s, Words::mayErase()},
            {u"readerExplained"_s, Words::readerExplained()},
            {u"restrictedExplained"_s, Words::restrictedExplained()},
            {u"seriesUpTo"_s, Words::seriesUpTo()},
            {u"ageLimitNote"_s, Words::ageLimitNote()},
            {u"codeToCreate"_s, Words::codeToCreate()},
            {u"codeFirst"_s, Words::codeFirst()},
            {u"recoveryTitle"_s, Words::recoveryTitle()},
            {u"recoveryExplained"_s, Words::recoveryExplained()},
            {u"recoveryNoted"_s, Words::recoveryNoted()},
            {u"recoveryCardExplained"_s, Words::recoveryCardExplained()},
            {u"recoveryRedraw"_s, Words::recoveryRedraw()},
            {u"recoveryRedrawNote"_s, Words::recoveryRedrawNote()},
            {u"recoverExplained"_s, Words::recoverExplained()},
            {u"recoveryField"_s, Words::recoveryField()},
            {u"newCodeField"_s, Words::newCodeField()},
            {u"replaceCode"_s, Words::replaceCode()},
            {u"currentCode"_s, Words::currentCode()},
            {u"currentCodeAsked"_s, Words::currentCodeAsked()},
            {u"noRecoveryCommand"_s, Words::noRecoveryCommand()},
            {u"codeAgain"_s, Words::codeAgain()},
            {u"aCode"_s, Words::aCode()},
            {u"whenCodeAsked"_s, Words::whenCodeAsked()},
            {u"toLeaveRestricted"_s, Words::toLeaveRestricted()},
            {u"alsoToComeBack"_s, Words::alsoToComeBack()},
            {u"principalExplained"_s, Words::principalExplained()},
            {u"codeHintFree"_s, Words::codeHintFree()},
            {u"principalKind"_s, Words::principalKind()},
            {u"readerKind"_s, Words::readerKind()},
            {u"restrictedKind"_s, Words::restrictedKind()},
            {u"youMark"_s, Words::youMark()},
            {u"retainedHere"_s, Words::retainedHere()},
            {u"eraseConsequence"_s, Words::eraseConsequence()},
            {u"eraseLeavesDevices"_s, Words::eraseLeavesDevices()},
            {u"saveProfile"_s, Words::saveProfile()},
            {u"firstCodeHint"_s, Words::firstCodeHint()},
            {u"bornIn"_s, Words::bornIn()},
            {u"monthHint"_s, Words::monthHint()},
            {u"yearHint"_s, Words::yearHint()},
            {u"profilesTab"_s, Words::profilesTab()},
            {u"whatEachMayDo"_s, Words::whatEachMayDo()},
            {u"devicesTab"_s, Words::devicesTab()},
            {u"aboutTab"_s, Words::aboutTab()},
            {u"atOpening"_s, Words::atOpening()},
            {u"opensOnThisComputer"_s, Words::opensOnThisComputer()},
            {u"askWhoReads"_s, Words::askWhoReads()},
            {u"otherDevices"_s, Words::otherDevices()},
            {u"removeDevice"_s, Words::removeDevice()},
            {u"shortcuts"_s, Words::shortcuts()},
            {u"shortcutsScope"_s, Words::appShortcutsScope()},
            {u"thisClient"_s, Words::thisClient()},
            {u"serverHeading"_s, Words::serverHeading()},
            {u"rightsExplained"_s, Words::rightsExplained()},
            {u"devicesExplained"_s, Words::devicesExplained()},
            {u"chooseItsProfile"_s, Words::chooseItsProfile()},
            {u"eraseExplained"_s, Words::eraseExplained()},
            {u"asksWhoReadsThere"_s, Words::asksWhoReadsThere()},
            {u"removeDeviceConsequence"_s, Words::removeDeviceConsequence()},
            {u"shortcutList"_s, shortcuts},
            {u"clientFacts"_s, client},
            {u"apiExplained"_s, Words::apiExplained()},
            {u"labels"_s, labels}};
}

QString ProfilesWords::saySwitchToProfile(const QString &name) const
{
    return Words::switchToProfile(name);
}

QString ProfilesWords::sayManagedByPrincipal(const QString &principal) const
{
    return Words::managedByPrincipal(principal);
}

QString ProfilesWords::sayOnlyReads(const QString &name) const
{
    return Words::onlyReads(name);
}

QString ProfilesWords::sayRemoveDevice(const QString &name) const
{
    return Words::removeDeviceQuestion(name);
}

QString ProfilesWords::sayEditProfile(const QString &name) const
{
    return Words::editProfile(name);
}

QString ProfilesWords::sayYearsOld(int age) const
{
    return Words::yearsOld(age);
}

QString ProfilesWords::sayCodeHintHeld(const QString &name) const
{
    return Words::codeHintHeld(name);
}

QString ProfilesWords::sayRetainedOn(const QString &device) const
{
    return Words::retainedOn(device);
}

QString ProfilesWords::saySeriesUpToYears(int age) const
{
    return Words::seriesUpToYears(age);
}

QString ProfilesWords::sayEraseProfile(const QString &name) const
{
    return Words::eraseProfile(name);
}

QString ProfilesWords::sayEraseProfileButton(const QString &name) const
{
    return Words::eraseProfileButton(name);
}

QString ProfilesWords::sayAddProfileButton(const QString &name) const
{
    return Words::addProfileButton(name);
}

QString ProfilesWords::sayPrincipalManages(const QString &principal) const
{
    return Words::principalManages(principal);
}

QString ProfilesWords::sayColourName(const QString &id, const QString &owner) const
{
    return Words::colourName(id, owner);
}

QString ProfilesWords::sayOpensOn(const QString &name) const
{
    return Words::opensOn(name);
}

QString ProfilesWords::sayDeviceSeen(const QVariant &milliseconds) const
{
    return milliseconds.isValid() && !milliseconds.isNull()
               ? Words::deviceSeen(milliseconds.toLongLong()) : QString();
}

QString ProfilesWords::saySeriesForYou(int count) const
{
    return Words::seriesForYou(count);
}

QString ProfilesWords::sayProfileLine(const QVariantMap &profile, const QStringList &marks) const
{
    const int age = profile.value(u"maxAge"_s).toInt();
    const Api::Kind said = Api::kind(profile.value(u"kind"_s).toString());
    return Words::profileLine(said, age > 0 ? std::optional<int>(age) : std::nullopt, marks);
}

void ProfilesSeating::take(const Api::Seating &seating)
{
    // A seating taken is newer than every question still out: a switch answered while the
    // list asked before it was on its way back was put back to the profile it had just left.
    ++m_generation;
    m_seating = seating;
    // The server's own word on whether this device must choose is the truth again.
    m_mustChoose = false;
    if (!m_seated) {
        m_seated = true;
        m_unproven = asksWhoReads() && isPrincipal()
                     && m_seating.code == Api::CodeScope::Everything;
    }
}

bool ProfilesSeating::failed(const Server::Answer &answer, int)
{
    if (answer.went()) {
        m_trouble.clear();
        return false;
    }
    m_trouble = answer.trouble;
    return true;
}

bool Profiles::failed(const Server::Answer &answer, int intent)
{
    if (answer.went()) {
        return ProfilesSeating::failed(answer, intent);
    }
    // `code` is the server's word for a missing or wrong code on any route that takes one.
    // `Server` words a 403 as the key's refusal, which is a different sentence about a
    // different thing.
    const bool recovering = intent == Recovering;
    const bool drawing = intent == Drawing || intent == DrawingAfterNewCode;
    if (intent == DrawingAfterNewCode) {
        emit recoveryFailed(Words::recoveryNotDrawn(answer.trouble));
        return true;
    }
    if (answer.status == 403
        && answer.body.object().value(u"error"_s).toString() == u"code"_s) {
        setTrouble(recovering ? Words::wrongRecovery() : Words::wrongCode());
        emit codeRefused();
    } else if (answer.status == 429) {
        // The pause after ten wrong codes. `Server` words a 429 as wrong keys, which is not
        // what was typed here.
        setTrouble(Words::tooManyTries(answer.retryAfter));
    } else {
        setTrouble(answer.trouble);
    }
    if (drawing)
        emit recoveryRefused(trouble());
    return true;
}

void ProfilesSeating::ask(Verb verb, const QString &path, const QJsonObject &body, const Then &ok,
                          int intent)
{
    if (!m_server) {
        m_trouble = Words::notSetUp(Words::Asking::State);
        emit changed();
        return;
    }
    ++m_out;
    emit changed();

    const Then then = [this, ok, intent](const Server::Answer &answer) {
        --m_out;
        if (failed(answer, intent)) {
            emit changed();
            return;
        }
        ok(answer);
    };
    const QByteArray bytes = QJsonDocument(body).toJson(QJsonDocument::Compact);
    switch (verb) {
    case Verb::Get:
        m_server->get(path, this, then);
        break;
    case Verb::Post:
        m_server->post(path, bytes, this, then);
        break;
    case Verb::Patch:
        m_server->patch(path, bytes, this, then);
        break;
    case Verb::Put:
        m_server->set(path, bytes, this, then);
        break;
    case Verb::Delete:
        if (body.isEmpty())
            m_server->remove(path, this, then);
        else
            m_server->remove(path, bytes, this, then);
        break;
    }
}

void ProfilesSeating::ask()
{
    reseat(false);
}

void ProfilesSeating::reseat(bool announce)
{
    ++m_generation;
    const int mine = m_generation;
    const QString before = active().value(u"id"_s).toString();
    ask(Verb::Get, u"/profiles"_s, {},
        [this, mine, announce, before](const Server::Answer &answer) {
        // A later question has been asked since: its answer is the newer one.
        if (mine != m_generation) {
            emit changed();
            return;
        }
        const Api::Read<Api::Seating> read = Api::seating(answer.body.object());
        if (!read.ok()) {
            m_trouble = read.trouble;
            emit changed();
            return;
        }
        take(*read.value);
        emit changed();
        if (announce && active().value(u"id"_s).toString() != before)
            emit switched();
    });
}

void Profiles::switchTo(const QString &id, const QString &code, bool keep)
{
    QJsonObject body{{u"id"_s, id}, {u"keep"_s, keep}};
    if (!code.isEmpty())
        body.insert(u"code"_s, code);
    ask(Verb::Put, u"/profiles/active"_s, body, [this, code](const Server::Answer &answer) {
        const Api::Read<Api::Seating> read = Api::seating(answer.body.object());
        if (!read.ok()) {
            setTrouble(read.trouble);
            emit changed();
            return;
        }
        // Keeping the profile already reading is not a switch: nothing shown under it is
        // stale, and saying so reloaded the whole shelf for a checkbox. Compared with the
        // profile read as, not the seat: a device that must choose sits on the principal, and
        // choosing the principal from there left the code window and « Qui lit ? » open.
        // A switch the code allowed is said even onto the profile already read as: a principal
        // not retained is asked the code to stay, and the code window and « Qui lit ? » wait
        // for it to let go.
        const bool another =
            read.value->active != active().value(u"id"_s).toString() || !code.isEmpty();
        setUnproven(false);
        take(*read.value);
        emit changed();
        if (another)
            emit switched();
    });
}

void Profiles::add(const QVariantMap &profile)
{
    // A profile made with the household's first code, the window that asks for it: the same
    // moment as `setCode`, and the same way back owed.
    const bool first = codeScope() == u"none"_s && !profile.value(u"code"_s).toString().isEmpty();
    const QString typed = profile.value(u"code"_s).toString();
    ask(Verb::Post, u"/profiles"_s, bodyOf(profile), [this, first, typed](const Server::Answer &) {
        ask();
        if (first)
            drawRecoveryAfterNewCode(typed);
    });
}

void Profiles::change(const QString &id, const QVariantMap &profile)
{
    ask(Verb::Patch, at(u"/profiles/"_s, id), bodyOf(profile),
        [this](const Server::Answer &) { ask(); });
}

void Profiles::remove(const QString &id)
{
    ask(Verb::Delete, at(u"/profiles/"_s, id), {}, [this](const Server::Answer &) { ask(); });
}

void Profiles::setCode(const QString &code, const QString &again, const QString &scope,
                       const QString &current)
{
    // The first code of a household is the moment a way back from forgetting it is owed: asked
    // for here and not left to a button nobody knows is there.
    const bool first = codeScope() == u"none"_s;
    QJsonObject body{{u"code"_s, code}, {u"codeAgain"_s, again}, {u"scope"_s, scope}};
    if (!current.isEmpty())
        body.insert(u"currentCode"_s, current);
    ask(Verb::Put, u"/profiles/code"_s, body, [this, first, code](const Server::Answer &) {
        ask();
        if (first)
            drawRecoveryAfterNewCode(code);
    });
}

void Profiles::drawRecoveryAfterNewCode(const QString &current)
{
    drawRecoveryAs(current, true);
}

void Profiles::drawRecovery(const QString &current)
{
    drawRecoveryAs(current, false);
}

void Profiles::drawRecoveryAs(const QString &current, bool afterNewCode)
{
    ask(Verb::Post, u"/profiles/code/recovery"_s, {{u"currentCode"_s, current}}, [this, afterNewCode](const Server::Answer &answer) {
        const Api::Read<QString> read = Api::recoveryCode(answer.body.object());
        if (!read.ok()) {
            emit changed();
            if (afterNewCode)
                emit recoveryFailed(Words::recoveryNotDrawn(read.trouble));
            else
                emit recoveryRefused(read.trouble);
            return;
        }
        // `changed` after it: a window waiting on the request that made the code is waiting on
        // `busy` to fall, and this was the last one out.
        emit changed();
        emit recoveryDrawn(*read.value);
    }, afterNewCode ? DrawingAfterNewCode : Drawing);
}

void Profiles::recover(const QString &recoveryCode, const QString &code, const QString &again)
{
    ask(Verb::Post, u"/profiles/code/recover"_s,
        {{u"recoveryCode"_s, recoveryCode}, {u"code"_s, code}, {u"codeAgain"_s, again}},
        [this](const Server::Answer &answer) {
            const Api::Read<QString> read = Api::recoveryCode(answer.body.object());
            ask();
            if (!read.ok()) {
                setTrouble(read.trouble);
                emit changed();
                return;
            }
            emit changed();
            emit codeRecovered(*read.value);
        }, Recovering);
}

void Profiles::clearCode(const QString &current)
{
    QJsonObject body;
    if (!current.isEmpty())
        body.insert(u"currentCode"_s, current);
    ask(Verb::Delete, u"/profiles/code"_s, body, [this](const Server::Answer &) { ask(); });
}

void Profiles::devices()
{
    ask(Verb::Get, u"/devices"_s, {}, [this](const Server::Answer &answer) {
        const Api::Read<QList<Api::DeviceSeat>> read = Api::deviceSeats(answer.body.object());
        if (!read.ok()) {
            setTrouble(read.trouble);
            emit changed();
            return;
        }
        m_devices.clear();
        for (const Api::DeviceSeat &one : *read.value) {
            m_devices.append(QVariantMap{{u"id"_s, one.id},
                                         {u"name"_s, one.name},
                                         {u"profile"_s, one.profile},
                                         {u"kept"_s, one.kept},
                                         {u"here"_s, one.here},
                                         {u"seenAt"_s, one.seenAt.has_value() ? QVariant(*one.seenAt)
                                                                  : QVariant()}});
        }
        emit changed();
    });
}

void Profiles::placeDevice(const QString &id, const QString &profile, bool kept)
{
    ask(Verb::Patch, at(u"/devices/"_s, id),
        {{u"profile"_s, profile}, {u"kept"_s, kept}},
        [this](const Server::Answer &answer) {
            devices();
            // Seating this device is a switch made from the settings: the server reads as the
            // new profile from its answer on, and what is on screen was asked as the old one.
            if (answer.body.object().value(u"here"_s).toBool())
                reseat(true);
        });
}

void Profiles::removeDevice(const QString &id)
{
    ask(Verb::Delete, at(u"/devices/"_s, id), {}, [this](const Server::Answer &) { devices(); });
}

void Profiles::reading()
{
    const QString asked = active().value(u"id"_s).toString();
    ask(Verb::Get, u"/profile/reading"_s, {}, [this, asked](const Server::Answer &answer) {
        // Another profile reads since: these are not its preferences.
        if (active().value(u"id"_s).toString() != asked)
            return;
        m_reading = answer.body.object().toVariantMap();
        emit changed();
        emit readingHeard();
    });
}

void Profiles::keepReading(const QVariantMap &preferences)
{
    ask(Verb::Put, u"/profile/reading"_s, QJsonObject::fromVariantMap(preferences),
        [this, preferences](const Server::Answer &) {
            m_reading = preferences;
            emit changed();
        });
}
