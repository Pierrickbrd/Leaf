// The keys' walk along one line of controls, which Tab and the arrows go along and Up and Down
// leave.
//
// The application bar and the row of filters each wrote this by hand — the stops, which one
// holds the focus, taking it at either end, and the same thirty lines of key handling — and
// the two had only their stops in common with `KeyWalk`: that one walks every stop of a
// page, where here the line is one, so Up and Down have nowhere to go along it and go out.
//
// Tab and Right go on, Shift+Tab and Left go back, except in a field, which keeps Left and
// Right for its caret. Past either end, and on Up and Down, it says so with `wentPast`, and
// where the focus goes next is the screen's business.

import QtQuick

QtObject {
    id: walk

    /// Whoever draws the line: its `stops()` answers the stops, left to right as drawn. Asked at
    /// every key, because a button that is not there is not a stop.
    required property var owner

    /// The line was walked past, or left by Up or Down; forward is down and to the right.
    signal wentPast(bool forward)

    function at(all) {
        for (let i = 0; i < all.length; ++i) {
            if (all[i].activeFocus)
                return i
        }
        return -1
    }

    /// Takes the focus by the first stop going forward, the last coming back. False when
    /// there is none, which sends the focus on to whatever is past the line.
    function take(forward) {
        const all = walk.owner.stops()
        if (all.length === 0)
            return false
        all[forward ? 0 : all.length - 1].forceActiveFocus(
            forward ? Qt.TabFocusReason : Qt.BacktabFocusReason)
        return true
    }

    /// Answers a key pressed on the line: true when it moved the focus or left.
    function step(event) {
        const all = walk.owner.stops()
        const here = walk.at(all)
        if (here < 0)
            return false

        const typing = all[here].cursorPosition !== undefined
        const shifted = (event.modifiers & Qt.ShiftModifier) !== 0
        const back = event.key === Qt.Key_Backtab || event.key === Qt.Key_Up
                || (event.key === Qt.Key_Tab && shifted)
                || (!typing && event.key === Qt.Key_Left)
        // Not a Tab with Shift held: that one is on the way back, and was counted on the way on.
        const on = (event.key === Qt.Key_Tab && !shifted) || event.key === Qt.Key_Down
                || (!typing && event.key === Qt.Key_Right)
        if (!back && !on)
            return false

        const leaves = event.key === Qt.Key_Down || event.key === Qt.Key_Up
        const to = here + (on ? 1 : -1)
        if (leaves || to < 0 || to >= all.length) {
            walk.wentPast(on)
            return true
        }
        all[to].forceActiveFocus(on ? Qt.TabFocusReason : Qt.BacktabFocusReason)
        return true
    }
}
