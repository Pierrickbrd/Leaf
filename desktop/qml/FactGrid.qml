// Two columns of facts side by side — or one, when the width cannot hold two without the values
// drifting away from their labels.
//
// The series page drew this twice, word for word but for the rows: the credits and the nature
// of the work on the page, then what the library holds and when it came, on a card. A change
// of the gap or of the rule for one column was made in one and found missing in the other.

import QtQuick
import Leaf

Grid {
    id: facts

    required property var firstRows
    required property var secondRows
    /// The width a column needs to be one of two, and the gap between them.
    required property real columnWidth
    required property real gap
    property string firstName: ""
    property string secondName: ""

    /// The first column's link was pressed (the people of the work).
    signal linkActivated()

    columns: width >= 2 * facts.columnWidth + facts.gap ? 2 : 1
    columnSpacing: facts.gap
    rowSpacing: Widths.scale.room(10)

    readonly property real side: columns === 1 ? width : (width - columnSpacing) / 2

    FactColumn {
        objectName: facts.firstName
        width: facts.side
        rows: facts.firstRows
        onLinkActivated: facts.linkActivated()
    }

    FactColumn {
        objectName: facts.secondName
        width: facts.side
        rows: facts.secondRows
    }
}
