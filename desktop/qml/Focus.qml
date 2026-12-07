pragma Singleton

// Where the keys are, asked of an item and not of the window.
//
// A list of the checking frame is built again whenever a card is read — every line is a new
// item — and the keys, which were on a line, go with it. Each of the two lists wrote the walk
// up the tree that tells « the keys are still inside » from « they fell back on what holds
// the list », and the third copy, inverted, was in `settle`. A guess about the focus that two
// places make differently is a list whose keys come back in one and are lost in the other.

import QtQuick

QtObject {
    /// Whether the keys are on `holder` or on something drawn inside it.
    function within(holder) {
        for (let at = holder.Window.activeFocusItem; at; at = at.parent) {
            if (at === holder)
                return true
        }
        return false
    }

    /// Whether the keys went with the line that held them: they are nowhere, or on `holder`
    /// itself or on what holds it — nothing a reader chose.
    function lostFrom(holder) {
        const held = holder.Window.activeFocusItem
        if (!held)
            return true
        for (let at = holder; at; at = at.parent) {
            if (at === held)
                return true
        }
        return false
    }
}
