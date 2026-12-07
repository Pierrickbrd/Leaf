// A command in the application bar: no permanent frame, one hover surface, one focus ring.

import QtQuick
import Leaf

Rectangle {
    id: button

    required property url source
    required property string label
    property string value
    property bool held: false
    /// The glyph's and the word's colour at rest; a button that must not be missed says `Theme.ink`.
    property color ink: Theme.inkSoft
    property bool toolTipSuppressed: false
    /// The popup this button opens, when it opens one. Given here rather than toggled by the
    /// caller so that no button can get the gesture wrong.
    property var popup: null
    /// Whether the popup was open when the press began — taken at the press and not at the
    /// release, see `PopupPress`. Writable on purpose: a synthetic click cannot begin with the
    /// popup already open, since the press itself closes it first, so `crosses-the-seam` sets
    /// it to say that the press found it open.
    property alias popupWasOpen: tap.wasOpen

    signal triggered()
    signal pointerEntered()

    readonly property bool hovered: pointer.hovered

    // A `compact` padding either side, as every small surface that opens or acts has; the
    // glyph a `label` from its word, as in every control. The 7 here was the only 7 in the
    // application (spacing audit, 23/10/2026). The box, not the glyph, stands at the gutter:
    // the hover surface is what lines up with the page, as the mark does.
    implicitWidth: Widths.space.compact + glyph.width
                   + (value.length > 0 ? Widths.space.label + word.implicitWidth : 0)
                   + Widths.space.compact
    width: implicitWidth
    height: Widths.scale.size(34)
    radius: Theme.buttonRadius
    color: held ? Theme.accentWash : (hovered ? Theme.onPaper : "transparent")
    /// Out of Qt's own traversal: the bar walks its stops itself, and the page walks from the
    /// bar into the screen below and back round. That order follows what the eye reads, which
    /// the item tree cannot express — see AppBar and ShelfView.
    activeFocusOnTab: false
    /// A stop of a screen that walks its stops with `KeyWalk` — the way back of a series page.
    readonly property bool keyStop: true

    Accessible.role: Accessible.Button
    Accessible.name: label
    Accessible.focusable: true
    Accessible.focused: activeFocus
    Accessible.onPressAction: button.press()

    /// What every way of pressing this button goes through. `wasOpen` is what the popup was
    /// doing when the gesture started, see `PopupPress.toggle`.
    function press(wasOpen) {
        tap.toggle(wasOpen)
        button.triggered()
    }

    // Once for a key held down, as `ActionButton` and `IconButton`: a held Enter opened the
    // popup and shut it again at the rate of the keyboard's repeat.
    Keys.onPressed: event => {
        if (Press.activates(event)) {
            if (!event.isAutoRepeat)
                button.press()
            event.accepted = true
        }
    }

    HoverHandler {
        id: pointer

        cursorShape: Qt.PointingHandCursor
        onHoveredChanged: {
            if (hovered)
                button.pointerEntered()
        }
    }

    PopupPress {
        id: tap

        popup: button.popup
        onPressedWith: open => button.press(open)
    }

    FocusRing {
        objectName: button.objectName + "-focus"
        cornerRadius: button.radius
    }

    Glyph {
        id: glyph

        x: Widths.space.compact
        anchors.verticalCenter: parent.verticalCenter
        side: Widths.scale.icon(24)
        source: button.source
        tint: button.held ? Theme.accent : button.ink
    }

    Text {
        id: word

        anchors.left: glyph.right
        anchors.leftMargin: Widths.space.label
        anchors.verticalCenter: parent.verticalCenter
        textFormat: Text.PlainText
        text: button.value
        visible: text.length > 0
        color: button.held ? Theme.accent : button.ink
        font.family: Theme.textFamily
        font.pixelSize: 14
        font.weight: Font.Medium
    }

    LeafToolTip {
        objectName: button.objectName + "-tooltip"
        visible: button.hovered && !button.toolTipSuppressed
        text: button.label
    }
}
