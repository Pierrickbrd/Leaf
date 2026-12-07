// One pill of a page's strip of tabs — the settings' sections, the search's scopes.
//
// Written once because the two were the same sixty lines copied, and had already drifted
// (one a stop of Tab and one not, one drawing its ring from the pointer's mode): a third
// would have drifted a third way. What differs stays with the strip: whether the pill is a
// stop of Tab, when its ring shows, and what a tap does besides choosing.

import QtQuick
import Leaf

Rectangle {
    id: tab

    /// What the pill says, worded in C++.
    required property string label
    property bool chosen: false
    /// When the keyboard ring is drawn; the pill's own focus unless a strip says otherwise.
    property bool ringShown: tab.activeFocus
    readonly property bool hovered: pointer.hovered

    /// A key or an assistive press: choose this one.
    signal activated()
    /// A click or a tap, for a strip that has more to do with the pointer than choose.
    signal tapped()

    width: word.implicitWidth + 26
    height: 34
    radius: height / 2
    color: chosen ? Theme.accentWash
                  : (hovered || activeFocus ? Theme.onPaper : "transparent")
    border.color: chosen ? Theme.accent : "transparent"
    border.width: 1

    Accessible.role: Accessible.PageTab
    Accessible.name: tab.label
    Accessible.selected: tab.chosen
    Accessible.focusable: true
    Accessible.focused: tab.activeFocus
    Accessible.onPressAction: tab.activated()

    Keys.onPressed: event => {
        if (Press.activates(event)) {
            tab.activated()
            event.accepted = true
        }
    }

    HoverHandler {
        id: pointer

        cursorShape: Qt.PointingHandCursor
    }

    TapHandler {
        gesturePolicy: TapHandler.ReleaseWithinBounds
        onTapped: tab.tapped()
    }

    Text {
        id: word

        objectName: tab.objectName + "-text"
        anchors.centerIn: parent
        textFormat: Text.PlainText
        text: tab.label
        color: tab.chosen ? Theme.accent : Theme.inkSoft
        font.family: Theme.textFamily
        font.pixelSize: 14
        font.weight: tab.chosen ? Font.Medium : Font.Normal
    }

    FocusRing {
        objectName: tab.objectName + "-focus"
        cornerRadius: tab.radius
        focused: tab.ringShown
    }
}
