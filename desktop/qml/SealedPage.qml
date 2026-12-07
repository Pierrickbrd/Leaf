// What stands in place of the common library while it is sealed and closed, and while it opens.
//
// A page and not a window, on purpose: a sealed library is not an interruption of something
// the person was doing but the state the application is in, and the bar above stays usable —
// the settings, the profile square and the personal library's padlock all lead somewhere that
// needs no index.
//
// **Three faces, one column.** Closed, for the principal, who has the recovery key: a field
// and « Ouvrir ». Closed, for anyone else: the sentence that says the principal must, and no
// field, because a field that cannot work is an invitation to try. Opening: a bar that moves.
// There is no percentage on it, because the server has none to give — see `Libraries`.
//
// **The key typed is never kept** past this page, and a wrong one leaves the field in error
// and the next attempt free. After a wrong guess the server's brake may come on: the field
// and the button are shut for as long as it says, counted down in words, so the key is not
// retyped into a wall.

import QtQuick
import Leaf

Rectangle {
    id: page

    /// Whether this profile can open the library at all: the principal alone has the key.
    property bool mayOpen: Profiles.isPrincipal
    /// The personal library whose password was accepted and whose index is being built.
    readonly property bool personalOpening: Libraries.inPersonal
                                            && Libraries.personalState === "opening"
    readonly property bool opening: personalOpening || Libraries.commonState === "opening"
    readonly property bool braked: Libraries.waitSeconds > 0

    objectName: "sealed-page"
    color: Theme.paper

    function submit() {
        if (page.braked || keyField.text.length === 0)
            return
        Libraries.unlockCommon(keyField.text)
    }

    // The field is for a key and nothing else: focus goes to it when the page shows, so that
    // the key can be typed or pasted without reaching for the mouse.
    function takeTheKeys() {
        if (visible && mayOpen && !opening)
            keyField.forceActiveFocus(Qt.OtherFocusReason)
    }
    // Also when what held the page back lets go while it is shown — an index finished opening,
    // a profile that may open it chosen: the focus was taken only at the instant of showing.
    onVisibleChanged: takeTheKeys()
    onMayOpenChanged: takeTheKeys()
    onOpeningChanged: takeTheKeys()

    Column {
        id: column

        anchors.centerIn: parent
        width: Math.min(parent.width - 2 * Widths.shelfMargin, Widths.scale.column(340))
        spacing: Widths.scale.room(10)

        Glyph {
            objectName: "sealed-glyph"
            anchors.horizontalCenter: parent.horizontalCenter
            side: Widths.scale.icon(28)
            source: page.opening ? "assets/icons/lock_open.svg" : "assets/icons/lock.svg"
            tint: Theme.inkSoft
        }

        Text {
            objectName: "sealed-title"
            width: parent.width
            textFormat: Text.PlainText
            text: page.opening ? LibraryCaptions.openingTitle : LibraryCaptions.sealedTitle
            color: Theme.ink
            font.family: Theme.displayFamily
            font.pixelSize: Widths.scale.display(page.opening ? 20 : 22)
            font.weight: Font.Bold
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
        }

        Text {
            objectName: "sealed-body"
            width: parent.width
            textFormat: Text.PlainText
            text: page.personalOpening ? LibraryCaptions.openingPersonalBody
                  : page.opening ? LibraryCaptions.openingBody
                  : page.mayOpen ? LibraryCaptions.sealedForThePrincipal
                                 : LibraryCaptions.sealedForAReader
            color: Theme.inkSoft
            font.family: Theme.textFamily
            font.pixelSize: Widths.scale.body(13)
            lineHeightMode: Text.FixedHeight
            lineHeight: Math.round(font.pixelSize * 1.45)
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
        }

        Item {
            width: 1
            height: Widths.scale.room(6)
            visible: page.opening || page.mayOpen
        }

        // The bar that says the server is working. Not a percentage: it sweeps.
        Rectangle {
            id: track

            objectName: "sealed-progress"
            visible: page.opening
            width: parent.width
            height: Widths.scale.size(3)
            radius: height / 2
            color: Theme.rule

            Rectangle {
                id: sweep

                height: parent.height
                width: parent.width * 0.35
                radius: height / 2
                color: Theme.accent

                // Goes and comes back inside the track, so that nothing has to be clipped to its
                // rounded ends: `clip` cuts to the box and not to the radius.
                SequentialAnimation on x {
                    running: track.visible
                    loops: Animation.Infinite
                    NumberAnimation {
                        from: 0
                        to: track.width - sweep.width
                        duration: 1100
                        easing.type: Easing.InOutQuad
                    }
                    NumberAnimation {
                        from: track.width - sweep.width
                        to: 0
                        duration: 1100
                        easing.type: Easing.InOutQuad
                    }
                }
            }
        }

        Text {
            objectName: "sealed-field-label"
            visible: !page.opening && page.mayOpen
            width: parent.width
            textFormat: Text.PlainText
            text: LibraryCaptions.recoveryKeyField
            color: Theme.inkSoft
            font.family: Theme.textFamily
            font.pixelSize: Widths.scale.body(11)
        }

        LeafField {
            id: keyField

            objectName: "sealed-key-field"
            visible: !page.opening && page.mayOpen
            width: parent.width
            scaled: true
            enabled: !page.braked
            placeholderText: LibraryCaptions.recoveryKeyHint
            // A key is read letter by letter against a sheet of paper: capitals, and a face
            // that does not turn 0 into O.
            font.capitalization: Font.AllUppercase
            inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
            onAccepted: page.submit()
            onTextEdited: Libraries.forgetRefusal()
            Accessible.name: LibraryCaptions.recoveryKeyField

            background: Rectangle {
                radius: 6
                color: Theme.onPaper
                border.width: 1
                border.color: Libraries.refused ? Theme.alert
                              : keyField.activeFocus ? Theme.accent : "transparent"
            }
        }

        Text {
            objectName: "sealed-trouble"
            visible: !page.opening && page.mayOpen && text.length > 0
            width: parent.width
            textFormat: Text.PlainText
            text: page.braked ? LibraryCaptions.tryAgainIn(Libraries.waitSeconds)
                              : Libraries.refused ? Libraries.trouble : ""
            color: Theme.alert
            font.family: Theme.textFamily
            font.pixelSize: Widths.scale.body(11)
            wrapMode: Text.Wrap
        }

        ActionButton {
            objectName: "sealed-open"
            visible: !page.opening && page.mayOpen
            anchors.horizontalCenter: parent.horizontalCenter
            scaled: true
            label: LibraryCaptions.openTheLibrary
            ready: !page.braked && keyField.text.length > 0
            onTriggered: page.submit()
        }
    }
}
