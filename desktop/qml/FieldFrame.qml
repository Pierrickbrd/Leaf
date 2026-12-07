// The box a value of a sheet is drawn in: a line to type in, a summary, a choice to open.
//
// Written once because three boxes of `ReviewField` each spelled the same radius, the same
// fill, and the same order of edges — the accent when it holds the keys, nothing for a value
// taken from above (which is dashed instead), red for a required value nobody gave, the rule
// otherwise — and a fourth edge learned in one of them would have been missing from the others.
// No fill when nothing can be typed into it: a value read-only drawn as the box one types in is
// a box clicked for nothing.

import QtQuick
import Leaf

Rectangle {
    id: frame

    /// The keys are in the box.
    property bool focused: false
    property bool editable: true
    /// The value is the one the sheet takes from above: grey, and edged in dashes.
    property bool inherited: false
    /// A required value nobody said.
    property bool lacking: false
    /// Edged in the rule when the keys are not in it. A box on a sheet of its own (a summary in
    /// an editing window) is told by its fill alone.
    property bool edged: true

    radius: Widths.scale.size(6)
    color: frame.editable && !frame.inherited ? Theme.onBar : "transparent"
    border.color: frame.focused ? Theme.accent
                  : frame.inherited ? "transparent"
                  : frame.lacking ? Theme.alert : frame.edged ? Theme.rule : "transparent"
    border.width: 1

    DashedEdge {
        anchors.fill: parent
        visible: frame.inherited && !frame.focused
        radius: frame.radius
        ink: Theme.inkFaint
        fill: "transparent"
    }
}
