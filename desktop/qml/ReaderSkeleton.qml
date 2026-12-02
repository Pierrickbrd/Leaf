// The page a volume has not given yet: one sheet, where the first page will be.
//
// Opening a volume — from the series, or from the end card of the one before — hid the stage
// and left the bare backdrop until the first page was decoded, which on a long volume over a
// slow link is a screen that says nothing for seconds and then jumps. The sheet is as tall as
// the stage and two thirds as wide, the proportion of a page whose own is not yet known: a
// single sheet, since whether the reader will see one page or a pair is read from the
// volume's first pages too.
//
// The washes are the backdrop's own light or dark and not the paper's: the reader's ground is
// the reader's choice (black, grey, white), and the paper's wash on a black ground is a
// shape nobody sees.

import QtQuick
import Leaf

SkeletonField {
    id: skeleton

    /// The reader's ground, as it is drawn.
    required property color backdrop

    readonly property real sheetHeight: skeleton.height
    readonly property real sheetWidth: Math.min(skeleton.width,
                                                Math.round(skeleton.sheetHeight * 2 / 3))
    readonly property bool onDark: skeleton.backdrop.hslLightness < 0.5

    objectName: "reader-skeleton"

    SkeletonBlock {
        objectName: "reader-skeleton-sheet"
        anchors.centerIn: parent
        width: skeleton.sheetWidth
        height: skeleton.sheetHeight
        radius: Widths.scale.size(4)
        color: skeleton.onDark ? Qt.rgba(1, 1, 1, 0.10) : Qt.rgba(0, 0, 0, 0.08)
        pulse: skeleton.pulse
    }
}
