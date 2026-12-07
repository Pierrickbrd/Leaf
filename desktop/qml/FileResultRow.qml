// A file hit: what matched first, then enough context to know what opening it means.

import QtQuick
import Leaf

Rectangle {
    id: row

    required property int index
    required property string kind
    required property string resultId
    required property string label
    required property string seriesId
    required property string seriesName
    required property string entryId
    required property string cover
    required property string context
    required property bool selected
    /// How tall a line is, which the list that holds the lines decides: the skeleton drawn
    /// while they load is as tall, and the number was written in three places.
    required property real rowHeight

    signal pointerEntered()
    signal pointerExited()
    signal activated()

    readonly property bool hovered: pointer.hovered

    objectName: "search-result-" + resultId
    height: row.rowHeight
    radius: Theme.buttonRadius
    color: selected || hovered ? Theme.onPaper : "transparent"

    Accessible.role: Accessible.ListItem
    Accessible.name: label
    Accessible.description: context
    Accessible.focusable: true
    Accessible.focused: selected
    Accessible.onPressAction: row.activated()

    HoverHandler {
        id: pointer
        cursorShape: Qt.PointingHandCursor
        onHoveredChanged: hovered ? row.pointerEntered() : row.pointerExited()
    }

    TapHandler {
        gesturePolicy: TapHandler.ReleaseWithinBounds
        onTapped: row.activated()
    }

    Item {
        id: coverFrame

        x: 8
        anchors.verticalCenter: parent.verticalCenter
        width: 36
        height: 54

        CoverShadow {
            under: "file-" + row.resultId
        }

        RoundedCover {
            anchors.fill: parent
            source: row.cover
            radius: 6
        }

        // The same hairline every other cover in this client wears, where this one drew a
        // rule of its own: one cover looking unlike the five others is one cover that reads
        // as a different kind of thing.
        CoverSkin { radius: 6 }
    }

    Text {
        id: resultName

        objectName: "search-name-" + row.resultId
        anchors.left: coverFrame.right
        anchors.leftMargin: 12
        anchors.right: arrow.left
        anchors.rightMargin: 12
        anchors.top: parent.top
        anchors.topMargin: 13
        text: row.label
        // What a hit is called and where it lives are the files' words: a chapter titled
        // « <b>x</b> » is shown as written, never drawn as markup.
        textFormat: Text.PlainText
        color: Theme.ink
        font.family: Theme.displayFamily
        font.pixelSize: 16
        font.weight: Font.DemiBold
        elide: Text.ElideRight
    }

    Text {
        objectName: "search-context-" + row.resultId
        anchors.left: resultName.left
        anchors.right: resultName.right
        anchors.top: resultName.bottom
        anchors.topMargin: 5
        text: row.context
        textFormat: Text.PlainText
        color: Theme.inkFaint
        font.family: Theme.textFamily
        font.pixelSize: 13
        elide: Text.ElideRight
    }

    Text {
        id: arrow

        anchors.right: parent.right
        anchors.rightMargin: 13
        anchors.verticalCenter: parent.verticalCenter
        textFormat: Text.PlainText
        text: "›"
        color: Theme.inkFaint
        font.family: Theme.textFamily
        font.pixelSize: 23
    }

    // An entry may keep a visible selection after a click, but its outline stays inside the
    // row. The generic ring deliberately grows outside its owner; inside a clipped ListView
    // that left only two long horizontal strokes and cut off both sides.
    Rectangle {
        anchors.fill: parent
        radius: row.radius
        color: "transparent"
        border.color: Theme.accent
        border.width: 2
        visible: row.selected
        antialiasing: true
    }
}
