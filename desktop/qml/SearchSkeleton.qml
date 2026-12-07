// The files a search has not found yet, as rows of the list they will be found in.
//
// A spinner under an empty page says that something is happening and nothing about what: the
// answer is a list of files, each a thumbnail and two lines, at the height `FileResultRow`
// has, so the first real row lands where its stand-in was. Three of them: a search is
// answered with ten at most in the overview, and a placeholder below the fold is work done
// for nobody.
//
// Only where the search has nothing at all to keep. The next page of a list that is already
// on screen keeps its small spinner under the last row — the rows are the answer to the
// last one, and replacing them would hide what is read.

import QtQuick
import Leaf

SkeletonField {
    id: skeleton

    readonly property int rows: 3
    /// The height of a result line, which the list of results decides.
    required property real rowHeight

    objectName: "search-skeleton"
    height: visible ? skeleton.rows * skeleton.rowHeight : 0

    Repeater {
        model: skeleton.rows

        Item {
            required property int index

            y: index * skeleton.rowHeight
            width: skeleton.width
            height: skeleton.rowHeight

            SkeletonBlock {
                x: 8
                y: 9
                width: 36
                height: 54
                pulse: skeleton.pulse
            }

            SkeletonBlock {
                x: 56
                y: 19
                width: Math.min(360, parent.width - 56 - 12)
                height: 13
                pulse: skeleton.pulse
            }

            SkeletonBlock {
                x: 56
                y: 42
                width: Math.min(220, parent.width - 56 - 12)
                height: 10
                pulse: skeleton.pulse
                weight: 0.7
            }
        }
    }
}
