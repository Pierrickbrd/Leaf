// A round icon button, sized by its icon rather than by a row of them.
//
// `BarButton` is the bar's button: it lays its glyph at twelve pixels from the left because a
// bar button may carry a word after it, and its height is the bar's. Forced into a square the
// size of a postage stamp — which is what the three dots on a cover are — the glyph fell
// outside the button it belonged to, and what was left looked broken because it was.

import QtQuick
import Leaf

Rectangle {
    id: button

    /// The icon's file name, without its path.
    required property string glyph
    /// What it does, for whoever reads the screen aloud. Never drawn.
    required property string label
    property int side: 20
    property color tint: Theme.inkSoft
    /// Drawn as though it were pressed in, for a button whose popup is open.
    property bool held: false
    /// The popup it opens, so that no caller can get the gesture wrong — the same care
    /// `BarButton` takes, through the same `PopupPress`.
    property var popup: null

    readonly property bool hovered: pointer.hovered

    signal triggered()

    width: 26
    height: 26
    radius: width / 2
    color: held || hovered ? Theme.onPaper : "transparent"

    // The fill comes and goes with the pointer; switched, it blinked on every button the
    // pointer crossed.
    Behavior on color {
        ColorAnimation {
            duration: Preferences.motion === Preferences.Instant ? 0 : 110
        }
    }

    Accessible.role: Accessible.Button
    Accessible.name: label
    Accessible.focusable: true
    Accessible.focused: button.activeFocus
    Accessible.onPressAction: button.press()

    /// A stop of a screen that walks its stops with `KeyWalk` — the list or grid switch of a
    /// series page. Inside the three dots it is never one: the dots are the stop.
    readonly property bool keyStop: true

    Keys.onPressed: event => {
        if (Press.activates(event)) {
            // Once for a key held down, as `ActionButton`.
            if (!event.isAutoRepeat)
                button.press()
            event.accepted = true
        }
    }

    FocusRing {
        objectName: button.objectName + "-focus"
        cornerRadius: button.radius
    }

    function press(open) {
        tap.toggle(open)
        button.triggered()
    }

    HoverHandler {
        id: pointer

        cursorShape: Qt.PointingHandCursor
    }

    PopupPress {
        id: tap

        popup: button.popup
        onPressedWith: open => button.press(open)
    }

    Glyph {
        anchors.centerIn: parent
        side: button.side
        source: "assets/icons/" + button.glyph + ".svg"
        tint: button.tint
    }
}
