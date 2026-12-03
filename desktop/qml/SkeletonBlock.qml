// One placeholder: a bar or a cover's shape, in the paper's own wash.
//
// `pulse` is its field's, passed in rather than found, so that the block can be tested alone
// and cannot be left breathing on its own; `weight` dims a line that stands for something
// secondary (a count under a name) without giving it another rhythm.

import QtQuick
import Leaf

Rectangle {
    /// The field's `pulse`.
    property real pulse: 1.0
    property real weight: 1.0

    radius: Widths.scale.size(4)
    color: Theme.onPaper
    opacity: pulse * weight
}
