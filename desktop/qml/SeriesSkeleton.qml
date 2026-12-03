// The only place a series page has nothing to keep: the first opening from the shelf.
//
// It has the **shape of the answer**, at the right height, so the first real line lands where
// its stand-in was. Not the header alone, as it was: a page that shows a cover's shape and
// then a rule and a list that were not announced moves everything under the header the
// moment it answers. So the tabs and the rows of the list are announced too, at the heights
// the real ones have (`header`, `tabs` and the row's own 46), and the list fills the screen
// and not one row more.
//
// It is also the list's alone (`whole: false`), for the page whose header has come and whose
// volumes have not: a series answers in two requests, and a header over an empty rule is a
// page that says « no volumes » for as long as the second takes. The rows are the same, from
// the top of the room they are given.
//
// One breath for the whole block, and the one the shelf has — `SkeletonField` — and nothing
// moves at all if the system asks for less animation.

import QtQuick
import Leaf

SkeletonField {
    id: skeleton

    /// The header's own height and the tabs': what the page lays out under them.
    /// The header and the tabs too, or only the rows of the list.
    property bool whole: true

    required property real headerHeight
    required property real tabsHeight
    /// The gap the page keeps between its header, its tabs and its list.
    required property real gap

    readonly property real rowHeight: 46
    readonly property real listTop: skeleton.whole
                                    ? skeleton.headerHeight + skeleton.gap + skeleton.tabsHeight
                                      + skeleton.gap
                                    : 0

    objectName: skeleton.whole ? "series-skeleton" : "volumes-skeleton"
    clip: true

    SkeletonBlock {
        visible: skeleton.whole
        width: 138
        height: skeleton.headerHeight
        radius: Theme.coverRadius
        pulse: skeleton.pulse
    }

    // Of different widths, because a universe, a title, an author and the facts under them are
    // not the same length. Identical bars look like nothing at all. Laid out at the places the
    // header's own lines will be, from its top.
    Repeater {
        model: skeleton.whole ? [
            { "y": 6, "w": 300, "h": 28 },
            { "y": 59, "w": 181, "h": 13 },
            { "y": 80, "w": 211, "h": 13 }
        ] : []

        SkeletonBlock {
            required property var modelData

            x: 160
            y: modelData.y
            width: modelData.w
            height: modelData.h
            radius: Widths.scale.size(modelData.h > 20 ? 6 : 5)
            pulse: skeleton.pulse
        }
    }

    Row {
        visible: skeleton.whole
        x: 160
        y: 110
        spacing: 6

        Repeater {
            model: [89, 67, 59, 73, 108, 106]

            SkeletonBlock {
                required property int modelData

                width: modelData
                height: 24
                radius: height / 2
                pulse: skeleton.pulse
            }
        }
    }

    // The two tabs' words and the rule under them.
    Item {
        visible: skeleton.whole
        y: skeleton.headerHeight + skeleton.gap
        width: skeleton.width
        height: skeleton.tabsHeight

        SkeletonBlock {
            x: 14
            y: Math.round((parent.height - height) / 2)
            width: 47
            height: 12
            pulse: skeleton.pulse
        }

        SkeletonBlock {
            x: 91
            y: Math.round((parent.height - height) / 2)
            width: 80
            height: 12
            pulse: skeleton.pulse
        }

        Rectangle {
            y: parent.height - height
            width: parent.width
            height: 1
            color: Theme.rule
        }
    }

    Repeater {
        model: Math.max(0, Math.ceil((skeleton.height - skeleton.listTop) / skeleton.rowHeight))

        Item {
            required property int index

            y: skeleton.listTop + index * skeleton.rowHeight
            width: skeleton.width
            height: skeleton.rowHeight

            SkeletonBlock {
                x: 9
                y: 17
                width: 14
                height: 11
                pulse: skeleton.pulse
            }

            SkeletonBlock {
                x: 36
                y: 17
                width: 170
                height: 12
                pulse: skeleton.pulse
            }

            SkeletonBlock {
                x: parent.width - 36 - 40 - 10 - width
                y: 18
                width: 35
                height: 10
                pulse: skeleton.pulse
            }

            SkeletonBlock {
                x: parent.width - 36 - width
                y: 13
                width: 40
                height: 20
                radius: 10
                pulse: skeleton.pulse
            }

            Rectangle {
                y: parent.height - height
                width: parent.width
                height: 1
                color: Theme.rule
            }
        }
    }
}
