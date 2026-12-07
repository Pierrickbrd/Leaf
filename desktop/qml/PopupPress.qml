// The tap of a button that opens a popup, and the answer to « open or shut? » taken at the
// press.
//
// Written once because `BarButton` and `IconButton` each carried the same twenty lines and
// the same explanation. Read at the release, the popup may already have closed itself: a
// press outside a popup shuts it, and a button that decides on the release then finds it
// closed and opens it again — one gesture, and the popup never appears to shut. Asked at the
// press, the answer is independent of which half the popup happened to act on and of any
// timing.

import QtQuick

TapHandler {
    id: tap

    /// The popup the button opens, when it opens one.
    property var popup: null
    /// Whether the popup was open when the press began.
    property bool wasOpen: false

    /// A tap, with what the popup was doing when it began.
    signal pressedWith(bool open)

    /// Opens the popup, or shuts it. `open` is what it was doing when the gesture started;
    /// left out, it is asked for now, which is right for a key press since a key cannot have
    /// closed anything on its way down.
    function toggle(open) {
        if (!tap.popup)
            return
        const was = open === undefined ? tap.popup.opened : open
        if (was)
            tap.popup.close()
        else
            tap.popup.open()
    }

    gesturePolicy: TapHandler.ReleaseWithinBounds
    onPressedChanged: {
        if (pressed)
            tap.wasOpen = tap.popup ? tap.popup.opened : false
    }
    onTapped: tap.pressedWith(tap.wasOpen)
}
