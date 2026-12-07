// The summary of a series or a volume in its editing window: its name above, a framed box that
// scrolls, and under it a line saying whose words these are when it has one to say.
//
// Written once because the two windows each carried the same fifty lines — the heading, the
// box and its accent when it holds the keys, the scroller, the text area with its colours —
// and differed only by the box's height and the line under it.

import QtQuick
import QtQuick.Controls
import Leaf

Column {
    id: field

    /// What the box is called, above it and for whoever reads the screen aloud.
    required property string heading
    /// The height of the box.
    required property int boxHeight
    /// The name the text area is found by.
    property string areaName: ""
    /// Under the box, in grey: whose words these are. Nothing when empty.
    property string note: ""

    /// What is written in it.
    property alias text: summary.text

    spacing: Widths.space.compact

    Text {
        textFormat: Text.PlainText
        text: field.heading
        color: Theme.inkFaint
        font.family: Theme.textFamily
        font.pixelSize: Widths.scale.caption(12)
        font.weight: Font.Medium
    }

    FieldFrame {
        width: parent.width
        height: field.boxHeight
        focused: summary.activeFocus
        edged: false

        Flickable {
            id: textScroll

            WheelBoost {
                flickable: textScroll
            }

            anchors.fill: parent
            anchors.margins: 6
            clip: true
            contentHeight: summary.implicitHeight
            boundsBehavior: Flickable.StopAtBounds

            TextArea.flickable: TextArea {
                id: summary

                objectName: field.areaName
                Accessible.name: field.heading
                activeFocusOnTab: true
                wrapMode: TextEdit.Wrap
                color: Theme.ink
                selectionColor: Theme.accent
                selectedTextColor: Theme.onAccent
                font.family: Theme.textFamily
                font.pixelSize: 14
                background: null
            }
        }
    }

    Text {
        width: parent.width
        visible: field.note.length > 0
        textFormat: Text.PlainText
        text: field.note
        color: Theme.inkFaint
        font.family: Theme.textFamily
        font.pixelSize: Widths.scale.caption(12)
        wrapMode: Text.WordWrap
    }
}
