#include "LibraryCaptions.h"

#include "Words.h"

#include <memory>

QString SealedCaptions::sealedTitle() const { return Words::sealedTitle(); }
QString SealedCaptions::sealedForThePrincipal() const { return Words::sealedForThePrincipal(); }
QString SealedCaptions::sealedForAReader() const { return Words::sealedForAReader(); }
QString SealedCaptions::recoveryKeyField() const { return Words::recoveryKeyField(); }
QString SealedCaptions::recoveryKeyHint() const { return Words::recoveryKeyHint(); }
QString SealedCaptions::openTheLibrary() const { return Words::openTheLibrary(); }
QString SealedCaptions::openingTitle() const { return Words::openingTitle(); }
QString SealedCaptions::openingBody() const { return Words::openingBody(); }
QString SealedCaptions::openingPersonalBody() const { return Words::openingPersonalBody(); }
LibraryCaptions *LibraryCaptions::create(QQmlEngine *, QJSEngine *)
{
    // Handed to the engine, which owns a singleton it asked for and deletes it: released only
    // at the last moment, so that nothing leaks between the construction and the hand-over.
    return std::make_unique<LibraryCaptions>().release();
}

QString LibraryCaptions::tryAgainIn(int seconds) const { return Words::tryAgainIn(seconds); }
QString SealedCaptions::personalLabel() const { return Words::personalLabel(); }
QString SealedCaptions::personalTip() const { return Words::personalTip(); }
QString SealedCaptions::personalPasswordTitle() const { return Words::personalPasswordTitle(); }
QString SealedCaptions::personalPasswordBody() const { return Words::personalPasswordBody(); }
QString SealedCaptions::passwordField() const { return Words::passwordField(); }
QString SealedCaptions::passwordAgainField() const { return Words::passwordAgainField(); }
QString SealedCaptions::passwordsDiffer() const { return Words::passwordsDiffer(); }
QString SealedCaptions::forgotPassword() const { return Words::forgotPassword(); }
QString SealedCaptions::createTitle() const { return Words::createTitle(); }
QString SealedCaptions::createBody() const { return Words::createBody(); }
QString SealedCaptions::colourHeading() const { return Words::colourHeading(); }
QString SealedCaptions::createAction() const { return Words::createAction(); }
QString KeyCaptions::keyTitle() const { return Words::keyTitle(); }
QString KeyCaptions::keyBody() const { return Words::keyBody(); }
QString KeyCaptions::keyNoted() const { return Words::keyNoted(); }
QString KeyCaptions::keyCopy() const { return Words::keyCopy(); }
QString KeyCaptions::keyDone() const { return Words::keyDone(); }
QString KeyCaptions::recoverTitle() const { return Words::recoverTitle(); }
QString KeyCaptions::recoverBody() const { return Words::recoverBody(); }
QString KeyCaptions::newPasswordField() const { return Words::newPasswordField(); }
QString KeyCaptions::currentPasswordField() const { return Words::currentPasswordField(); }
QString KeyCaptions::changePasswordTitle() const { return Words::changePasswordTitle(); }
QString KeyCaptions::changeAction() const { return Words::changeAction(); }
QString KeyCaptions::deleteTitle() const { return Words::deleteTitle(); }
QString KeyCaptions::deleteBody() const { return Words::deleteBody(); }
QString KeyCaptions::deleteAction() const { return Words::deleteAction(); }
QString KeyCaptions::deletePersonal() const { return Words::deletePersonal(); }
QString KeyCaptions::createPersonal() const { return Words::createPersonal(); }
QString KeyCaptions::cancelAction() const { return Words::cancelAction(); }
QString KeyCaptions::stateOpen() const { return Words::stateOpen(); }
QString KeyCaptions::stateLocked() const { return Words::stateLocked(); }
QString KeyCaptions::stateAbsent() const { return Words::stateAbsent(); }
QString LibraryCaptions::lockAfterIdle() const { return Words::lockAfterIdle(); }
QString LibraryCaptions::lockNow() const { return Words::lockNow(); }
QString LibraryCaptions::leaveTitle() const { return Words::leaveTitle(); }
QString LibraryCaptions::leaveBody() const { return Words::leaveBody(); }
QString LibraryCaptions::leaveStay() const { return Words::leaveStay(); }
QString LibraryCaptions::leaveGo() const { return Words::leaveGo(); }
QString LibraryCaptions::importIntoCommon() const { return Words::importIntoCommon(); }
QString LibraryCaptions::importIntoPersonal() const { return Words::importIntoPersonal(); }
QString LibraryCaptions::emptyPersonalTitle() const { return Words::emptyPersonalTitle(); }
QString LibraryCaptions::emptyPersonalBody() const { return Words::emptyPersonalBody(); }
QString LibraryCaptions::emptyPersonalAction() const { return Words::emptyPersonalAction(); }
QString LibraryCaptions::personalCreated() const { return Words::personalCreated(); }
QString LibraryCaptions::personalCreatedDetail() const { return Words::personalCreatedDetail(); }
QString LibraryCaptions::personalLockedIdle() const { return Words::personalLockedIdle(); }
QString LibraryCaptions::personalLockedIdleDetail() const { return Words::personalLockedIdleDetail(); }
QString LibraryCaptions::reopen() const { return Words::reopen(); }
QString LibraryCaptions::personalShortcut() const { return Words::personalShortcut(); }
