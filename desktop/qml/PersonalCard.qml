// « Ma bibliothèque perso » on the settings screen: whether it exists and is open, the colour it
// wears, and the four things to do to it — lock it, change its password, make it, erase it.
//
// It asks and does not open anything itself: the windows are the shell's, as the profile's are,
// so the card says which face of `PersonalDialog` it wants and the shell opens it.
//
// Not drawn for a profile without a personal library to have. Erasing is the principal's alone,
// because the server refuses it to anyone else and a command that cannot work is not offered.

import QtQuick
import Leaf

SettingsCard {
    id: card

    /// `create`, `password` or `delete`, as `PersonalDialog.ask` takes them.
    signal asked(string face)

    objectName: "settings-personal"
    title: LibraryCaptions.personalLabel

    readonly property bool exists: Libraries.personalState !== "absent"
                                   && Libraries.personalState !== "none"

    SettingsLine {
        objectName: "settings-personal-state"
        width: parent.width
        label: Libraries.personalState === "absent" ? LibraryCaptions.stateAbsent
               : Libraries.personalState === "open" ? LibraryCaptions.stateOpen
               : LibraryCaptions.stateLocked
        strong: true
    }

    SettingsNote {
        objectName: "settings-personal-idle"
        width: parent.width
        visible: card.exists
        text: LibraryCaptions.lockAfterIdle
        muted: true
    }

    LeafTextAction {
        objectName: "settings-personal-lock"
        activeFocusOnTab: true
        visible: Libraries.inPersonal
        enabled: !Libraries.held
        label: LibraryCaptions.lockNow
        onTriggered: Libraries.leave()
    }

    PaletteChoice {
        objectName: "settings-personal-colours"
        width: parent.width
        visible: card.exists
        chosen: Libraries.personalColor
        onPicked: id => Libraries.chooseColor(id)
    }

    LeafTextAction {
        objectName: "settings-personal-password"
        activeFocusOnTab: true
        visible: card.exists
        label: LibraryCaptions.changePasswordTitle
        onTriggered: card.asked("password")
    }

    LeafTextAction {
        objectName: "settings-personal-create"
        activeFocusOnTab: true
        visible: !card.exists && Libraries.available
        label: LibraryCaptions.createPersonal
        onTriggered: card.asked("create")
    }

    LeafTextAction {
        objectName: "settings-personal-delete"
        activeFocusOnTab: true
        visible: card.exists && Profiles.isPrincipal
        alarming: true
        label: LibraryCaptions.deletePersonal
        onTriggered: card.asked("delete")
    }
}
