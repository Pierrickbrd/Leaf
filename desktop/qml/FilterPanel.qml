// Every axis the row cannot draw, under the button that opens them.
//
// The row of pills says what you are looking at; this says what you *could* look at. It
// holds what the row has no width for: a row has four pills' worth and a library has
// twenty-eight authors, so the row keeps the two axes worth a glance and everything else
// lives here, one heading per axis.
//
// **And only what the row cannot draw.** Read status and medium sit permanently as pills an
// inch below the button, so repeating them here offered the same choice twice within one
// glance — see `drawnAlready`. What the row drops for being too long to hold, this picks
// back up, so no axis falls between the two.
//
// Anchored under the button rather than a drawer or a modal, for the same reason the sort
// menu is: a screen with one grammar of opening is a screen a reader learns once. And it
// leaves the shelf visible beside it — you can watch what you are narrowing while you narrow
// it, which is the whole argument for applying a choice as it is made.

import QtQuick
import QtQuick.Controls
import Leaf

Popup {
    id: panel

    /// Replaceable for the same reason `FilterPills` has one: so the QML can be exercised
    /// against stand-ins. The application never assigns either.
    property var source: Filters
    property var shelf: Shelf
    /// Which population the counts describe, the same question the row answers. A panel
    /// opened above a list of files counts files.
    property bool overFiles: false
    /// The axes the row underneath already draws, which this one leaves out. Read status and
    /// medium are permanently on screen as pills, right under the button that opens this, so
    /// offering them here again is the same choice in two places — and the one the hand is
    /// not aiming at is the one it hits by accident. Named rather than hard-coded: the row
    /// drops an axis it cannot hold, and this has to pick it back up when it does.
    property var drawnAlready: []
    /// Short enough to be taken in at a glance, and so unfolded from the start. Its own
    /// number and not `atMostOnScreen`: that one says how tall an axis may get, this one
    /// says how much of the panel may be open at once, and eight axes unfolded is a wall.
    readonly property int shortEnoughToUnfold: 5

    readonly property var axes: {
        const all = overFiles ? source.fileAxes : source.axes
        const kept = []
        for (const one of all) {
            if (drawnAlready.indexOf(one.axis) < 0)
                kept.push(one)
        }
        return kept
    }
    readonly property int litCount: {
        let total = 0
        for (const key in shelf.narrowing)
            total += shelf.narrowing[key].length
        return total
    }

    objectName: "filter-panel"
    // A card of words: `column(380)`, so it grows with them and not with the window, and
    // never past the window less the gutter it hangs from and the one it keeps on the right.
    // At a fixed 380 a text size half as large again wrapped every author in two.
    width: {
        const words = Widths.scale.column(380)
        const overlay = Overlay.overlay
        return overlay ? Math.max(0, Math.min(words, overlay.width - 2 * Widths.space.gutter))
                       : words
    }
    // Bounded by the window and never by its own content: a panel that runs off the bottom
    // is a panel whose last axis nobody knows is there.
    //
    // And by the room under the button, not the window's height less a guess. Bounded by the
    // window, a panel taller than what was left below its button was pushed up by `margins`
    // until it fitted — over the button that opened it, on any window short enough, so the
    // one command that closes it was under it.
    height: Math.min(sheet.implicitHeight + 2 * padding,
                     Math.max(Widths.scale.size(160), roomBelow))
    /// The space between the button and the panel hung under it: `compact`, as every menu's.
    property real gap: Widths.space.compact
    /// From the button's foot to the window's, less the gap above the panel and the margin
    /// below it. Measured from the button and not from `y`: `y` is where the panel ended up,
    /// and a panel already pushed up read its own room from there, found itself fitting, and
    /// stayed over the button. Read again at each opening — `visible` is in it for that —
    /// and whenever the window changes height: `mapToItem` alone tells a binding nothing.
    readonly property real roomBelow: {
        const overlay = Overlay.overlay
        if (!overlay || !parent || !visible)
            return 520
        return overlay.height - parent.mapToItem(overlay, 0, parent.height).y - gap - margins
    }
    // One padding for every menu and panel of the application, where the sort menu had 8,
    // this 8 and the editions 4 (spacing audit, 23/10/2026).
    padding: Widths.space.compact
    // Held off the window's edge as a page is.
    margins: Widths.space.gutter
    modal: false
    focus: true
    // OutsideParent and not Outside. The panel's parent is the button that opens it, so a
    // press on that button is *inside* the parent and does not close anything — the button's
    // own tap then toggles. With plain `CloseOnPressOutside` the press closed the panel and
    // the release reopened it, so clicking the button while it was open did nothing visible.
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent

    function narrowingWith(axis, value) {
        const narrowing = {}
        for (const key in shelf.narrowing)
            narrowing[key] = shelf.narrowing[key].slice()
        const lit = narrowing[axis] ? narrowing[axis] : []
        const at = lit.indexOf(value)
        if (at >= 0)
            lit.splice(at, 1)
        else
            lit.push(value)
        narrowing[axis] = lit
        return narrowing
    }

    function toggle(axis, value) {
        shelf.filterBy(narrowingWith(axis, value))
    }

    function isLit(axis, value) {
        const lit = shelf.narrowing[axis]
        return lit !== undefined && lit.indexOf(value) >= 0
    }

    function litOn(axis) {
        const lit = shelf.narrowing[axis]
        return lit === undefined ? 0 : lit.length
    }

    background: Item {
        Rectangle {
            objectName: "filter-panel-surface"
            anchors.fill: parent
            radius: Theme.buttonRadius
            color: Theme.surface
            border.color: Theme.rule
            border.width: 1

            CardLift { level: CardLift.Menu }
        }
    }

    enter: Transition {
        NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 110 }
    }

    exit: Transition {
        NumberAnimation { property: "opacity"; from: 1; to: 0; duration: 80 }
    }

    contentItem: Item {
        id: sheet

        implicitHeight: heading.height + axesColumn.height
        // The panel's keys, walked here: opened from its button, it took the focus and
        // gave it to nothing, so Tab and the arrows reached none of its rows — and went
        // round the shelf behind it instead. The walk goes round the panel, not out of it:
        // Escape is the way out, back to the button.
        focus: true

        KeyWalk {
            id: walk

            region: sheet
            onWentPast: forward => walk.take(forward)
            onReached: stop => {
                const top = stop.mapToItem(list.contentItem, 0, 0).y
                if (top < 0 || top > list.contentHeight)
                    return
                if (top < list.contentY)
                    list.contentY = top
                else if (top + stop.height > list.contentY + list.height)
                    list.contentY = Math.min(list.contentHeight - list.height,
                                             top + stop.height - list.height)
            }
        }

        Keys.onPressed: event => event.accepted = walk.step(event)

        Item {
            id: heading

            objectName: "filter-panel-heading"
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: Math.max(Widths.scale.size(32), headingWords.implicitHeight
                                                    + Widths.space.compact)

            Text {
                id: headingWords

                anchors.left: parent.left
                anchors.leftMargin: Widths.scale.size(6)
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                text: BarCaptions.filterLabel
                color: Theme.inkFaint
                font.family: Theme.textFamily
                font.pixelSize: Widths.scale.caption(12)
                font.weight: Font.Medium
                font.capitalization: Font.AllUppercase
                font.letterSpacing: Widths.scale.letters(0.8)
            }

            // Shown only when there is something to clear: a command that can do nothing is
            // a command a reader has to read before learning it does nothing.
            LeafTextAction {
                objectName: "clear-every-filter"
                anchors.right: parent.right
                anchors.rightMargin: Widths.space.tight
                anchors.verticalCenter: parent.verticalCenter
                scaled: true
                visible: panel.litCount > 0
                label: BarCaptions.clearFiltersLabel
                onTriggered: panel.shelf.filterBy({})
            }
        }

        Flickable {
            id: list

            WheelBoost {
                flickable: list
            }

            objectName: "filter-panel-axes"
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: heading.bottom
            anchors.bottom: parent.bottom
            contentWidth: width
            contentHeight: axesColumn.height
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            Column {
                id: axesColumn

                width: list.width
                spacing: Widths.space.tight

                // A count, and each axis reads its own entry. Handed the list, the open
                // panel was rebuilt whenever a count moved — every axis folded again, what was
                // typed into one gone, the scroll back at the top — for a number changing in
                // one row.
                Repeater {
                    model: panel.axes.length

                    delegate: FilterAxis {
                        id: one

                        required property int index
                        readonly property var modelData: panel.axes[index]
                                                         ?? ({ "axis": "", "title": "",
                                                               "values": [] })

                        width: axesColumn.width
                        axis: modelData.axis
                        title: modelData.title
                        values: modelData.values
                        litHere: panel.litOn(modelData.axis)
                        // Short axes open because a reader takes them in at a glance; long
                        // ones folded, because eight axes unfolded is a wall and a wall is
                        // read by nobody. An axis holding a lit value opens whatever its
                        // length: a filter in force must never be out of sight.
                        startsOpen: modelData.values.length <= panel.shortEnoughToUnfold
                                    || litHere > 0
                        lit: (value) => panel.isLit(modelData.axis, value)
                        onPicked: value => panel.toggle(modelData.axis, value)
                    }
                }

                Text {
                    objectName: "filter-panel-nothing"
                    x: Widths.scale.size(6)
                    width: axesColumn.width - 2 * x
                    visible: panel.axes.length === 0
                    textFormat: Text.PlainText
                    text: BarCaptions.nothingToFilterLabel
                    color: Theme.inkSoft
                    font.family: Theme.textFamily
                    font.pixelSize: Widths.scale.body(13)
                    wrapMode: Text.Wrap
                    topPadding: Widths.scale.size(6)
                    bottomPadding: Widths.space.row
                }
            }
        }
    }
}
