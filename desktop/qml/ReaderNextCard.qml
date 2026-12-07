// What the reader offers when the last page of a book has been turned.
//
// A book that simply stopped sent the reader back to the series page to find the next volume
// themselves, which is the one moment they are most likely to want it (spec §07). So the last
// page stays, veiled and not hidden, and the card of `ReaderEndFace` floats at the middle of it:
// what was finished, the volume that follows on its own picture, one filled button to read it,
// and two quiet ways out. When nothing follows, the card says so and keeps only the way back.
//
// **It shows `Reader`'s state and decides nothing.** `Reader.atTheEnd` raises it and the three
// outcomes leave as signals for the view to carry out: the view already owns the turns, Escape
// and `Navigation`, and a second place that knew what « forward » means here is how a button and
// a key come to disagree.
//
// **It follows the window as the dock does** (`Widths.scale`), and is never wider nor taller than
// the window leaves: on a short window what it holds scrolls inside it rather than off the screen.

import QtQuick
import Leaf

Item {
    id: end

    /// The button, or a turn forward, which is the same thing.
    signal readNextRequested()
    signal backToSeriesRequested()
    /// « Rester sur cette page », and Escape.
    signal stayRequested()

    readonly property bool followed: face.followed

    /// Whether a point of the view is on the card itself and not on the veil round it.
    function holds(x, y) {
        return x >= face.x && x < face.x + face.width && y >= face.y && y < face.y + face.height
    }

    objectName: "reader-end"
    visible: Reader.atTheEnd

    // The page is veiled, not hidden: the reader finished it a moment ago and may want to
    // look at it again. Darker in the dark theme, where the paper is already dim.
    Rectangle {
        anchors.fill: parent
        color: Theme.dark ? Qt.rgba(0, 0, 0, 0.55) : Qt.rgba(0.047, 0.063, 0.055, 0.42)
    }

    ReaderEndFace {
        id: face

        prefix: "reader-end"
        x: Math.round((end.width - face.width) / 2)
        y: Math.round((end.height - face.height) / 2)
        width: Math.min(end.width - 32, Widths.scale.column(380))
        room: end.height - 32
        onReadNextRequested: end.readNextRequested()
        onBackToSeriesRequested: end.backToSeriesRequested()
        onStayRequested: end.stayRequested()
    }
}
