// « Changer de profil ? » — asked in the personal library, before « Qui lit ? » opens.
//
// Another profile reading is another person at the screen, and the personal library is the
// first one's alone: it is locked before the question is asked, so this says so beforehand.
// Staying is the way that loses nothing, and the one Enter takes.

import QtQuick
import QtQuick.Controls
import Leaf

LeafDialog {
    id: leave

    objectName: "leave-dialog"
    initialFocus: stay

    /// Locked and asked who reads: the shell does both.
    signal confirmed()

    drawnWidth: 400
    lineSpacing: Widths.space.block

    Text {
        objectName: "leave-title"
        width: parent.width
        textFormat: Text.PlainText
        text: LibraryCaptions.leaveTitle
        color: Theme.ink
        font.family: Theme.displayFamily
        font.pixelSize: 22
        font.weight: Font.Bold
        wrapMode: Text.Wrap
    }

    Text {
        width: parent.width
        textFormat: Text.PlainText
        text: LibraryCaptions.leaveBody
        color: Theme.inkSoft
        font.family: Theme.textFamily
        font.pixelSize: 13
        lineHeight: 1.35
        wrapMode: Text.Wrap
    }

    commands: [
        LeafTextAction {
            id: stay

            objectName: "leave-stay"
            anchors.verticalCenter: parent.verticalCenter
            focus: true
            activeFocusOnTab: true
            label: LibraryCaptions.leaveStay
            onTriggered: leave.close()
        },

        ActionButton {
            objectName: "leave-go"
            label: LibraryCaptions.leaveGo
            onTriggered: {
                leave.close()
                leave.confirmed()
            }
        }
    ]
}
