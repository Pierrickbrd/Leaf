// Every window of the personal library, in one: its password, its creation, the recovery key
// shown once, the way back from a forgotten password, a new password, and the erasing.
//
// One window and six faces, because they hand over to each other — creation ends on the key,
// the key on the library being open — and six popups would have each had to know which of the
// others to open next. `mode` says which face is up; the server's answer moves it on.
//
// Nothing typed outlives the window. The recovery key is the exception that proves the rule:
// it is drawn once, from `Libraries.recoveryKey`, and the window closes only on the box that
// says it was noted — not on Escape and not on a click beside it, as `RecoveryDialog` does for
// a profile's code.

import QtQuick
import QtQuick.Controls
import Leaf

LeafDialog {
    id: dialog

    /// `unlock`, `create`, `key`, `recover`, `password` or `delete`.
    property string mode: "unlock"
    property bool waiting: false
    property string chosen: ""
    /// What the window itself found wrong before asking the server anything.
    property string mine: ""
    readonly property string said: mine.length > 0 ? mine
                                   : (Libraries.refused || Libraries.trouble.length > 0)
                                     ? Libraries.trouble : ""
    readonly property bool braked: Libraries.waitSeconds > 0

    function ask(face) {
        dialog.mode = face
        dialog.created = false
        dialog.chosen = Theme.palettes.length > 0 ? Theme.palettes[0].id : ""
        dialog.reset()
        dialog.open()
    }

    function reset() {
        first.clear()
        second.clear()
        third.clear()
        noted.checked = false
        dialog.mine = ""
        dialog.waiting = false
        Libraries.forgetRefusal()
    }

    function submit() {
        if (dialog.waiting || dialog.braked)
            return
        dialog.mine = ""
        if (mode === "unlock") {
            if (first.text.length === 0)
                return
            dialog.waiting = true
            Libraries.enter(first.text)
        } else if (mode === "create") {
            if (first.text.length === 0 || dialog.chosen.length === 0)
                return
            if (first.text !== second.text) {
                dialog.mine = LibraryCaptions.passwordsDiffer
                return
            }
            dialog.waiting = true
            Libraries.create(first.text, dialog.chosen)
        } else if (mode === "recover") {
            if (first.text.length === 0 || second.text.length === 0)
                return
            dialog.waiting = true
            Libraries.recover(first.text, second.text)
        } else if (mode === "password") {
            if (first.text.length === 0 || second.text.length === 0)
                return
            if (second.text !== third.text) {
                dialog.mine = LibraryCaptions.passwordsDiffer
                return
            }
            dialog.waiting = true
            Libraries.changePassword(first.text, second.text)
        } else if (mode === "delete") {
            dialog.waiting = true
            Libraries.remove(Profiles.active.id)
        }
    }

    objectName: "personal-dialog"
    initialFocus: mode === "key" ? noted : mode === "delete" ? cancel : first
    drawnWidth: 420
    lineSpacing: Widths.space.block
    // The key is not to be lost to a stray click, and a request out is not to be cancelled
    // by a window that then does what it was asked anyway.
    closePolicy: (dialog.mode === "key" || dialog.waiting) ? Popup.NoAutoClose
                                                            : Popup.CloseOnEscape
    onClosed: {
        dialog.reset()
        Libraries.keyKept()
    }

    Connections {
        target: Libraries

        // Entered: the personal library is on screen, and this window has done its work.
        function onSwitched() {
            if (dialog.visible && dialog.mode !== "key")
                dialog.close()
        }

        // Made or recovered: the key is what the window shows next.
        function onKeyToShow() {
            dialog.waiting = false
            dialog.created = dialog.mode === "create"
            dialog.mode = "key"
        }

        function onChanged() {
            if (!dialog.waiting || Libraries.busy)
                return
            dialog.waiting = false
            if (dialog.mode === "unlock" || dialog.mode === "create" || dialog.mode === "recover")
                return
            if (dialog.said.length === 0)
                dialog.close()
        }
    }

    Glyph {
        anchors.horizontalCenter: parent.horizontalCenter
        side: 36
        source: dialog.mode === "key" ? "assets/icons/lock_open.svg" : "assets/icons/lock.svg"
        tint: Theme.accent
    }

    Text {
        objectName: "personal-title"
        width: parent.width
        horizontalAlignment: Text.AlignHCenter
        textFormat: Text.PlainText
        text: dialog.mode === "create" ? LibraryCaptions.createTitle
              : dialog.mode === "key" ? LibraryCaptions.keyTitle
              : dialog.mode === "recover" ? LibraryCaptions.recoverTitle
              : dialog.mode === "password" ? LibraryCaptions.changePasswordTitle
              : dialog.mode === "delete" ? LibraryCaptions.deleteTitle
              : LibraryCaptions.personalPasswordTitle
        color: Theme.ink
        font.family: Theme.displayFamily
        font.pixelSize: 24
        font.weight: Font.Bold
        wrapMode: Text.Wrap
    }

    Text {
        objectName: "personal-body"
        width: parent.width
        horizontalAlignment: Text.AlignHCenter
        textFormat: Text.PlainText
        text: dialog.mode === "create" ? LibraryCaptions.createBody
              : dialog.mode === "key" ? LibraryCaptions.keyBody
              : dialog.mode === "recover" ? LibraryCaptions.recoverBody
              : dialog.mode === "delete" ? LibraryCaptions.deleteBody
              : dialog.mode === "password" ? "" : LibraryCaptions.personalPasswordBody
        visible: text.length > 0
        color: Theme.inkSoft
        font.family: Theme.textFamily
        font.pixelSize: 13
        lineHeight: 1.35
        wrapMode: Text.Wrap
    }

    // The recovery key, in the groups it is read in: thirteen of four, in the face a
    // command is set in so that no 0 is taken for an O.
    Rectangle {
        objectName: "personal-key-box"
        visible: dialog.mode === "key"
        anchors.horizontalCenter: parent.horizontalCenter
        width: parent.width
        height: shown.implicitHeight + 28
        radius: 10
        color: Theme.onBar

        FocusRing {
            cornerRadius: 10
            focused: shown.activeFocus
        }

        TextEdit {
            id: shown

            objectName: "personal-key"
            anchors.centerIn: parent
            width: parent.width - 28
            readOnly: true
            selectByMouse: true
            activeFocusOnTab: true
            onActiveFocusChanged: activeFocus ? selectAll() : deselect()
            textFormat: Text.PlainText
            // Four groups to a line, cut at a group and never inside one; the line ends are
            // spaces to the server's reading of a typed key, so a copy of this is still a key.
            text: dialog.mode === "key"
                  ? Libraries.recoveryKey.replace(/(\S{4}-\S{4}-\S{4}-\S{4})-/g, "$1\n") : ""
            horizontalAlignment: TextEdit.AlignHCenter
            wrapMode: TextEdit.WordWrap
            color: Theme.ink
            selectionColor: Theme.accent
            selectedTextColor: Theme.onAccent
            font.family: Theme.commandFamily
            font.pixelSize: 15
            font.weight: Font.Medium
        }
    }

    LeafCheck {
        id: noted

        objectName: "personal-key-noted"
        visible: dialog.mode === "key"
        label: LibraryCaptions.keyNoted
        onToggled: wanted => noted.checked = wanted
    }

    // What is typed: up to three fields, whose labels the face decides.
    Column {
        width: parent.width
        spacing: 10
        visible: dialog.mode !== "key" && dialog.mode !== "delete"

        LeafField {
            id: first

            objectName: "personal-field-1"
            width: parent.width
            activeFocusOnTab: true
            echoMode: dialog.mode === "recover" ? TextInput.Normal : TextInput.Password
            font.capitalization: dialog.mode === "recover" ? Font.AllUppercase : Font.MixedCase
            enabled: !dialog.braked
            placeholderText: dialog.mode === "recover" ? LibraryCaptions.recoveryKeyField
                             : dialog.mode === "password" ? LibraryCaptions.currentPasswordField
                             : LibraryCaptions.passwordField
            inputMethodHints: Qt.ImhSensitiveData | Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
            Accessible.name: placeholderText
            onTextEdited: {
                dialog.mine = ""
                Libraries.forgetRefusal()
            }
            onAccepted: dialog.mode === "unlock" ? dialog.submit() : second.forceActiveFocus()
        }

        LeafField {
            id: second

            objectName: "personal-field-2"
            width: parent.width
            visible: dialog.mode !== "unlock"
            activeFocusOnTab: true
            echoMode: TextInput.Password
            placeholderText: dialog.mode === "create" ? LibraryCaptions.passwordAgainField
                                                      : LibraryCaptions.newPasswordField
            inputMethodHints: Qt.ImhSensitiveData | Qt.ImhNoPredictiveText
            Accessible.name: placeholderText
            onTextEdited: dialog.mine = ""
            onAccepted: (dialog.mode === "password") ? third.forceActiveFocus() : dialog.submit()
        }

        LeafField {
            id: third

            objectName: "personal-field-3"
            width: parent.width
            visible: dialog.mode === "password"
            activeFocusOnTab: true
            echoMode: TextInput.Password
            placeholderText: LibraryCaptions.passwordAgainField
            inputMethodHints: Qt.ImhSensitiveData | Qt.ImhNoPredictiveText
            Accessible.name: placeholderText
            onTextEdited: dialog.mine = ""
            onAccepted: dialog.submit()
        }
    }

    Text {
        objectName: "personal-forgot"
        visible: dialog.mode === "unlock"
        width: parent.width
        horizontalAlignment: Text.AlignHCenter
        textFormat: Text.PlainText
        text: LibraryCaptions.forgotPassword
        color: Theme.accent
        font.family: Theme.textFamily
        font.pixelSize: 13
        activeFocusOnTab: true
        Accessible.role: Accessible.Button
        Accessible.name: text
        Accessible.onPressAction: dialog.ask("recover")
        Keys.onPressed: event => {
            if (event.key === Qt.Key_Space || event.key === Qt.Key_Return
                    || event.key === Qt.Key_Enter) {
                dialog.ask("recover")
                event.accepted = true
            }
        }

        FocusRing {
            cornerRadius: 4
        }

        HoverHandler { cursorShape: Qt.PointingHandCursor }
        TapHandler {
            gesturePolicy: TapHandler.ReleaseWithinBounds
            onTapped: dialog.ask("recover")
        }
    }

    // The colour the library wears, chosen once and changed from the settings.
    Column {
        objectName: "personal-colours"
        visible: dialog.mode === "create"
        width: parent.width
        spacing: 8

        Text {
            width: parent.width
            textFormat: Text.PlainText
            text: LibraryCaptions.colourHeading
            color: Theme.inkSoft
            font.family: Theme.textFamily
            font.pixelSize: 11
        }

        PaletteChoice {
            width: parent.width
            chosen: dialog.chosen
            onPicked: id => dialog.chosen = id
        }
    }

    Text {
        objectName: "personal-trouble"
        visible: dialog.said.length > 0 || dialog.braked
        width: parent.width
        horizontalAlignment: Text.AlignHCenter
        textFormat: Text.PlainText
        text: dialog.braked ? LibraryCaptions.tryAgainIn(Libraries.waitSeconds) : dialog.said
        color: Theme.alert
        font.family: Theme.textFamily
        font.pixelSize: 12
        wrapMode: Text.Wrap
    }

    commands: [
        LeafTextAction {
            id: cancel

            objectName: "personal-cancel"
            anchors.verticalCenter: parent.verticalCenter
            visible: dialog.mode !== "key"
            activeFocusOnTab: true
            label: LibraryCaptions.cancelAction
            enabled: !dialog.waiting
            onTriggered: dialog.close()
        },

        ActionButton {
            objectName: "personal-copy"
            visible: dialog.mode === "key"
            label: LibraryCaptions.keyCopy
            onTriggered: {
                shown.forceActiveFocus()
                shown.selectAll()
                shown.copy()
            }
        },

        ActionButton {
            objectName: "personal-confirm"
            danger: dialog.mode === "delete"
            label: dialog.mode === "create" ? LibraryCaptions.createAction
                   : dialog.mode === "key" ? LibraryCaptions.keyDone
                   : dialog.mode === "recover" ? LibraryCaptions.recoverTitle
                   : dialog.mode === "password" ? LibraryCaptions.changeAction
                   : dialog.mode === "delete" ? LibraryCaptions.deleteAction
                   : LibraryCaptions.openTheLibrary
            ready: !dialog.waiting && !dialog.braked && (dialog.mode !== "key" || noted.checked)
            onTriggered: {
                if (dialog.mode === "key") {
                    const created = dialog.created
                    dialog.close()
                    if (created)
                        dialog.keyKeptAfterCreation()
                } else {
                    dialog.submit()
                }
            }
        }
    ]

    /// Whether the key on screen is the one of a library made just now, so that the page
    /// can say so once the window is gone.
    property bool created: false
    signal keyKeptAfterCreation()
}
