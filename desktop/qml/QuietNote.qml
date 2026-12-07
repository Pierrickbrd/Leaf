// The quiet box every aside of the checking frame sits in: why those files, why nothing is
// offered here, what becomes of the ComicInfo.
//
// Written once because the same rectangle — the radius, the paper's wash, the rule's edge, the
// row's padding — was typed at five places, and the sixth, the alarming one, was a sixth
// variant. A note that says something is wrong is its wash alone in the alert's colour, an
// edge of the same colour as its fill being no edge at all.
//
// With words of its own it is as tall as they are; holding something else, its user gives it
// the height.

import QtQuick
import Leaf

Rectangle {
    id: note

    /// What it says; empty when it holds something of its own instead.
    property string text: ""
    property bool alarming: false
    /// The name the words are found by.
    property string wordsName: ""

    height: words.implicitHeight + 2 * Widths.space.row
    radius: Widths.scale.size(10)
    color: note.alarming ? Theme.alertWash : Theme.onPaper
    border.color: Theme.rule
    border.width: note.alarming ? 0 : 1

    Text {
        id: words

        objectName: note.wordsName
        anchors.fill: parent
        anchors.margins: Widths.space.row
        visible: note.text.length > 0
        text: note.text
        textFormat: Text.PlainText
        color: note.alarming ? Theme.alert : Theme.inkSoft
        font.family: Theme.textFamily
        font.pixelSize: Widths.scale.caption(12)
        font.weight: note.alarming ? Font.Medium : Font.Normal
        lineHeight: 1.3
        wrapMode: Text.WordWrap

        Accessible.role: note.alarming ? Accessible.AlertMessage : Accessible.StaticText
        Accessible.name: text
    }
}
