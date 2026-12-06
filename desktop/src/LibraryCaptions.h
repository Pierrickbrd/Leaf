#pragma once

// What the pages and windows of the libraries say: the sealed common library, its opening, and
// the personal library.
//
// Nothing here decides anything. `Words` holds the French and the typography, `Libraries` holds
// the state; this is the one place QML reads a sentence from, so that a screen never spells one.

#include <QObject>
#include <QQmlEngine>
#include <QString>

/// The first layer of the captions: the sealed common library, the opening, and the first
/// sentences of the personal one — its label, its password and its making. Three classes and
/// not one because QML reads fifty-seven sentences from here and a class of that many getters
/// is past what `cpp:S1448` lets one hold; the split is by what a window says, not by size.
class SealedCaptions : public QObject
{
    Q_OBJECT
    QML_ANONYMOUS

    Q_PROPERTY(QString sealedTitle READ sealedTitle CONSTANT)
    Q_PROPERTY(QString sealedForThePrincipal READ sealedForThePrincipal CONSTANT)
    Q_PROPERTY(QString sealedForAReader READ sealedForAReader CONSTANT)
    Q_PROPERTY(QString recoveryKeyField READ recoveryKeyField CONSTANT)
    Q_PROPERTY(QString recoveryKeyHint READ recoveryKeyHint CONSTANT)
    Q_PROPERTY(QString openTheLibrary READ openTheLibrary CONSTANT)
    Q_PROPERTY(QString openingTitle READ openingTitle CONSTANT)
    Q_PROPERTY(QString openingBody READ openingBody CONSTANT)
    Q_PROPERTY(QString openingPersonalBody READ openingPersonalBody CONSTANT)
    Q_PROPERTY(QString personalLabel READ personalLabel CONSTANT)
    Q_PROPERTY(QString personalTip READ personalTip CONSTANT)
    Q_PROPERTY(QString personalPasswordTitle READ personalPasswordTitle CONSTANT)
    Q_PROPERTY(QString personalPasswordBody READ personalPasswordBody CONSTANT)
    Q_PROPERTY(QString passwordField READ passwordField CONSTANT)
    Q_PROPERTY(QString passwordAgainField READ passwordAgainField CONSTANT)
    Q_PROPERTY(QString passwordsDiffer READ passwordsDiffer CONSTANT)
    Q_PROPERTY(QString forgotPassword READ forgotPassword CONSTANT)
    Q_PROPERTY(QString createTitle READ createTitle CONSTANT)
    Q_PROPERTY(QString createBody READ createBody CONSTANT)
    Q_PROPERTY(QString colourHeading READ colourHeading CONSTANT)
    Q_PROPERTY(QString createAction READ createAction CONSTANT)

public:
    using QObject::QObject;

    QString sealedTitle() const;
    QString sealedForThePrincipal() const;
    QString sealedForAReader() const;
    QString recoveryKeyField() const;
    QString recoveryKeyHint() const;
    QString openTheLibrary() const;
    QString openingTitle() const;
    QString openingBody() const;
    QString openingPersonalBody() const;
    QString personalLabel() const;
    QString personalTip() const;
    QString personalPasswordTitle() const;
    QString personalPasswordBody() const;
    QString passwordField() const;
    QString passwordAgainField() const;
    QString passwordsDiffer() const;
    QString forgotPassword() const;
    QString createTitle() const;
    QString createBody() const;
    QString colourHeading() const;
    QString createAction() const;
};

/// The second layer: the recovery key, a forgotten or changed password, the deletion, and the
/// three states a personal library is shown in.
class KeyCaptions : public SealedCaptions
{
    Q_OBJECT
    QML_ANONYMOUS

    Q_PROPERTY(QString keyTitle READ keyTitle CONSTANT)
    Q_PROPERTY(QString keyBody READ keyBody CONSTANT)
    Q_PROPERTY(QString keyNoted READ keyNoted CONSTANT)
    Q_PROPERTY(QString keyCopy READ keyCopy CONSTANT)
    Q_PROPERTY(QString keyDone READ keyDone CONSTANT)
    Q_PROPERTY(QString recoverTitle READ recoverTitle CONSTANT)
    Q_PROPERTY(QString recoverBody READ recoverBody CONSTANT)
    Q_PROPERTY(QString newPasswordField READ newPasswordField CONSTANT)
    Q_PROPERTY(QString currentPasswordField READ currentPasswordField CONSTANT)
    Q_PROPERTY(QString changePasswordTitle READ changePasswordTitle CONSTANT)
    Q_PROPERTY(QString changeAction READ changeAction CONSTANT)
    Q_PROPERTY(QString deleteTitle READ deleteTitle CONSTANT)
    Q_PROPERTY(QString deleteBody READ deleteBody CONSTANT)
    Q_PROPERTY(QString deleteAction READ deleteAction CONSTANT)
    Q_PROPERTY(QString deletePersonal READ deletePersonal CONSTANT)
    Q_PROPERTY(QString createPersonal READ createPersonal CONSTANT)
    Q_PROPERTY(QString cancelAction READ cancelAction CONSTANT)
    Q_PROPERTY(QString stateOpen READ stateOpen CONSTANT)
    Q_PROPERTY(QString stateLocked READ stateLocked CONSTANT)
    Q_PROPERTY(QString stateAbsent READ stateAbsent CONSTANT)

public:
    using SealedCaptions::SealedCaptions;

    QString keyTitle() const;
    QString keyBody() const;
    QString keyNoted() const;
    QString keyCopy() const;
    QString keyDone() const;
    QString recoverTitle() const;
    QString recoverBody() const;
    QString newPasswordField() const;
    QString currentPasswordField() const;
    QString changePasswordTitle() const;
    QString changeAction() const;
    QString deleteTitle() const;
    QString deleteBody() const;
    QString deleteAction() const;
    QString deletePersonal() const;
    QString createPersonal() const;
    QString cancelAction() const;
    QString stateOpen() const;
    QString stateLocked() const;
    QString stateAbsent() const;
};

class LibraryCaptions final : public KeyCaptions
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QString lockAfterIdle READ lockAfterIdle CONSTANT)
    Q_PROPERTY(QString lockNow READ lockNow CONSTANT)
    Q_PROPERTY(QString leaveTitle READ leaveTitle CONSTANT)
    Q_PROPERTY(QString leaveBody READ leaveBody CONSTANT)
    Q_PROPERTY(QString leaveStay READ leaveStay CONSTANT)
    Q_PROPERTY(QString leaveGo READ leaveGo CONSTANT)
    Q_PROPERTY(QString importIntoCommon READ importIntoCommon CONSTANT)
    Q_PROPERTY(QString importIntoPersonal READ importIntoPersonal CONSTANT)
    Q_PROPERTY(QString emptyPersonalTitle READ emptyPersonalTitle CONSTANT)
    Q_PROPERTY(QString emptyPersonalBody READ emptyPersonalBody CONSTANT)
    Q_PROPERTY(QString emptyPersonalAction READ emptyPersonalAction CONSTANT)
    Q_PROPERTY(QString personalCreated READ personalCreated CONSTANT)
    Q_PROPERTY(QString personalCreatedDetail READ personalCreatedDetail CONSTANT)
    Q_PROPERTY(QString personalLockedIdle READ personalLockedIdle CONSTANT)
    Q_PROPERTY(QString personalLockedIdleDetail READ personalLockedIdleDetail CONSTANT)
    Q_PROPERTY(QString reopen READ reopen CONSTANT)
    Q_PROPERTY(QString personalShortcut READ personalShortcut CONSTANT)

public:
    using KeyCaptions::KeyCaptions;

    static LibraryCaptions *create(QQmlEngine *, QJSEngine *);

    QString lockAfterIdle() const;
    QString lockNow() const;
    QString leaveTitle() const;
    QString leaveBody() const;
    QString leaveStay() const;
    QString leaveGo() const;
    QString importIntoCommon() const;
    QString importIntoPersonal() const;
    QString emptyPersonalTitle() const;
    QString emptyPersonalBody() const;
    QString emptyPersonalAction() const;
    QString personalCreated() const;
    QString personalCreatedDetail() const;
    QString personalLockedIdle() const;
    QString personalLockedIdleDetail() const;
    QString reopen() const;
    QString personalShortcut() const;

    /// « Trop d’essais ratés. Réessayez dans 12 secondes. » — counted down by the page.
    Q_INVOKABLE QString tryAgainIn(int seconds) const;
};
