// What the shelf looks like before it has anything to show.
//
// A spinner in the middle of an empty page says "something is happening" and nothing else:
// it does not say what is coming, how much of it, or where it will land, so the page jumps
// the moment it arrives. These are the shape of the answer — cover, title, second line, in
// the grid's own cells — so the first real tile lands where its placeholder already was.
//
// Only ever drawn when there is genuinely nothing to keep, and only once the wait is long
// enough to be one — both are `SkeletonField`'s. A reader changing a filter keeps the shelf
// they had until the new one arrives, and never sees this.

import QtQuick
import Leaf

SkeletonField {
    id: skeleton

    required property real cellWidth
    required property real cellHeight
    required property real coverWidth
    required property real coverHeight
    /// The room a real tile keeps left of and above its cover, for its focus ring: given to
    /// the placeholders too, so the first cover lands exactly where its shape stood.
    required property real clearance

    objectName: "shelf-skeleton"

    /// Enough to fill the height on screen and not one more: a placeholder below the fold is
    /// work done for nobody, and the count is only ever a guess at what the page holds.
    readonly property int columns: Math.max(1, Math.floor(width / Math.max(1, cellWidth)))
    readonly property int rows: Math.max(1, Math.ceil(height / Math.max(1, cellHeight)))

    TileLines {
        id: lines
    }

    Column {
        x: skeleton.clearance
        y: skeleton.clearance
        width: skeleton.width - 2 * skeleton.clearance
        spacing: 0

        Repeater {
            model: skeleton.rows

            Row {
                spacing: 0

                Repeater {
                    model: skeleton.columns

                    Item {
                        width: skeleton.cellWidth
                        height: skeleton.cellHeight

                        SkeletonBlock {
                            objectName: "skeleton-cover"
                            width: skeleton.coverWidth
                            height: skeleton.coverHeight
                            radius: Theme.coverRadius
                            pulse: skeleton.pulse
                        }

                        // Where the name's first line and the count will land, from the
                        // same lines the tile draws: placeholders drawn at 12 and 32 under
                        // the cover stood where the words of 1100 used to be, not the ones
                        // a smaller window or a larger text size gives.
                        SkeletonBlock {
                            y: skeleton.coverHeight + lines.above
                               + Math.round((lines.titleLine - height) / 2)
                            width: skeleton.coverWidth * 0.72
                            height: Math.round(lines.titleLine * 0.6)
                            pulse: skeleton.pulse
                        }

                        SkeletonBlock {
                            y: skeleton.coverHeight + lines.above + lines.titleLine
                               + lines.between + Math.round((lines.countLine - height) / 2)
                            width: skeleton.coverWidth * 0.42
                            height: Math.round(lines.countLine * 0.55)
                            pulse: skeleton.pulse
                            weight: 0.7
                        }
                    }
                }
            }
        }
    }
}
