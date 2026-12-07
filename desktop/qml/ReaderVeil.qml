// The veil over the page when the reader offers what comes next.
//
// The page is veiled, not hidden: the reader finished it a moment ago and may want to look at
// it again. Darker in the dark theme, where the paper is already dim. Written once, for the end
// card and the offer of the next chapter, which each drew the same rectangle.

import QtQuick
import Leaf

Rectangle {
    anchors.fill: parent
    color: Theme.dark ? Qt.rgba(0, 0, 0, 0.55) : Qt.rgba(0.047, 0.063, 0.055, 0.42)
}
