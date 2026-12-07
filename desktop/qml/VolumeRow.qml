// One file of an edition, on a line.
//
// **The menu is always there**, which is what settles the layout of the rest. A gutter was
// reserved for it and left empty until the pointer crossed the row: the page count could not
// jump, but the row was drawn with two centimetres of nothing on its right and its two
// margins were not the same width — visibly so, on a wide window. Drawn always, it is the
// last thing in the row like any other, and both sides breathe the same.
//
// A rule under every line, including the last. Five volumes on a tall window were five rows
// floating in a page that did not appear to end; the rule says where the list stops.

import QtQuick
import Leaf

Item {
    id: row

    required property string entryId
    required property string number
    required property string title
    required property string pages
    /// « 42 % », what a webtoon says in place of its pages, as its tile does: a chapter is one
    /// strip, and « 187 p. » beside it counts nothing a reader goes by.
    property string readPercent: ""
    property bool webtoon: false
    required property int state
    required property real howFarRead
    required property string timesFinished
    /// « Non lu », worded in C++ like everything else on this screen.
    required property string neverReadWord
    /// What the menu in the gutter commands this file through, and the name a copy of it is
    /// offered under.
    required property string seriesId
    required property string fileName
    /// The last line of the list draws no rule: a rule under the last row is a table's
    /// bottom edge, and this is a list that ends.
    required property bool last

    /// Whether this is the one the reader stands in. Several files can be open at once — a
    /// webtoon read two chapters deep — and a wash on each said « here » twice, which looked
    /// like a hover that never left. The ring still says « started » on every one of them.
    property bool current: state === Entries.State.InProgress

    readonly property bool missing: state === Entries.State.Missing
    readonly property bool hovered: pointer.hovered || commands.opened

    signal opened()
    signal reimportAsked()
    signal chapterAsked()
    property int chapters: 0
    /// What the file is called, for its menu: `Series.entryNoun`.
    property int noun: 0
    /// Who made this volume, when it is not who the series says: a grey line under the title.
    property string credits: ""

    // Opening a file is reading it: the line and the cover both lead to the reader, at the
    // page where reading stopped. Here rather than where the row is placed, so the list and
    // the grid cannot open one book two ways.
    onOpened: Navigation.open(Navigation.Reader, { "series": row.seriesId, "entry": row.entryId })

    /// Picked with others, to be commanded together: see `Selection`.
    readonly property bool picked: Selection.ids.includes(row.entryId)

    /// Opens, unless something is already picked: then it picks one more. See `SeriesTile`.
    function activate() {
        if (Selection.active)
            Selection.toggle(row.entryId, row.seriesId, row.noun)
        else
            row.opened()
    }

    objectName: "volume-" + (row.entryId.length > 0 ? row.entryId : "missing-" + row.number)
    implicitHeight: 46

    Accessible.role: Accessible.ListItem
    Accessible.name: row.number + " " + row.title
    Accessible.description: row.missing ? row.title : row.pages
    Accessible.focusable: true
    Accessible.focused: row.activeFocus
    Accessible.selected: row.picked

    /// A stop of the page's walk — see `KeyWalk` — unless it is a hole, which opens nothing.
    readonly property bool keyStop: !row.missing

    Keys.onPressed: event => {
        if (Press.activates(event)) {
            // A key held down is one press: Enter held reopened the volume in a loop.
            if (event.isAutoRepeat) {
                event.accepted = true
                return
            }
            if (event.modifiers & (Qt.ControlModifier | Qt.ShiftModifier))
                Selection.toggle(row.entryId, row.seriesId, row.noun)
            else
                row.activate()
            event.accepted = true
        } else if (event.key === Qt.Key_Menu
                   || (event.key === Qt.Key_F10 && (event.modifiers & Qt.ShiftModifier))) {
            commands.show()
            event.accepted = true
        }
    }

    FocusRing {
        objectName: row.objectName + "-focus"
        cornerRadius: 8
        thickness: 2
    }

    // Not a file, so there is nothing to open and nothing to command. A hole in a collection
    // is drawn and left alone.
    HoverHandler {
        id: pointer

        enabled: !row.missing
        cursorShape: Qt.PointingHandCursor
    }

    TapHandler {
        gesturePolicy: TapHandler.ReleaseWithinBounds
        acceptedModifiers: Qt.NoModifier
        enabled: !row.missing
        onTapped: row.activate()
    }

    PickHandler {
        enabled: !row.missing
        onToggled: Selection.toggle(row.entryId, row.seriesId, row.noun)
    }

    // The secondary button opens the same menu as the three dots, under the pointer.
    TapHandler {
        acceptedButtons: Qt.RightButton
        gesturePolicy: TapHandler.ReleaseWithinBounds
        enabled: !row.missing
        onTapped: point => commands.showAt(row, point.position)
    }

    // The one being read wears the wash, which is how this client says « here » everywhere
    // else. Hovering is quieter than that, and the two do not fight: a hovered row that is
    // also the one in progress stays the one in progress.
    //
    // One pixel taller than the row, upwards, so that it lies over the rule the row above
    // draws at its foot. Drawn after that row, it covers it — where it is flat. Its corners
    // are not, which is why the rules stop short of them; see below.
    Rectangle {
        id: wash

        anchors.fill: parent
        anchors.topMargin: -1
        radius: 8
        color: row.state === Entries.State.InProgress && row.current ? Theme.accentWash
                               : (row.hovered ? Theme.onPaper : "transparent")
    }

    // Picked is a ring, not a wash: the wash already says « being read », and a picked line
    // that is also the one in progress must show both.
    Rectangle {
        objectName: "picked-" + row.entryId
        anchors.fill: parent
        radius: 8
        visible: row.picked
        color: "transparent"
        border.color: Theme.accent
        border.width: 2
        antialiasing: true
    }

    // A hole in a collection is hatched rather than coloured: it is not a state of a file,
    // it is the absence of one, and a wash would have read as a fourth reading state.
    Canvas {
        id: dashedEdge

        anchors.fill: parent
        visible: row.missing
        antialiasing: true

        onPaint: {
            const context = getContext("2d")
            context.reset()
            context.strokeStyle = Theme.inkFaint
            context.globalAlpha = 0.09
            context.lineWidth = 1
            for (let at = -height; at < width; at += 10) {
                context.beginPath()
                context.moveTo(at, height)
                context.lineTo(at + height, 0)
                context.stroke()
            }
        }

        // The colours are read in `onPaint`, which no binding follows: a canvas stays in the
        // palette it was painted in until it is asked to paint again.
        Connections {
            target: Theme

            function onChanged() {
                dashedEdge.requestPaint()
            }
        }
    }

    // A hair, and not under the last: thirty full-strength lines down a page would be a
    // table's grid, and what is read here is the titles. A washed row — hovered or being read
    // — closes its own wash, so it carries none either.
    //
    // Short of both edges by the wash's radius. Drawn the full width, the rule above a
    // hovered row ran on past its rounded corners: a straight bar sticking out of either side
    // of a soft shape. Kept within the flat of it, it vanishes under the wash whole.
    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: wash.radius
        anchors.rightMargin: wash.radius
        anchors.bottom: parent.bottom
        height: 1
        visible: !row.last && !(row.state === Entries.State.InProgress && row.current) && !row.hovered
        color: Theme.rule
        opacity: 0.55
    }

    Row {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.rightMargin: 6
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: 6
        spacing: 10

        Text {
            id: no

            width: 28
            textFormat: Text.PlainText
            text: row.number
            color: row.missing ? Theme.inkFaint : Theme.inkSoft
            font.family: Theme.displayFamily
            font.pixelSize: 15
            font.weight: Font.DemiBold
            horizontalAlignment: Text.AlignRight
            anchors.verticalCenter: parent.verticalCenter
        }

        Column {
            // What is left once everything with a fixed width has taken its share: the two
            // margins, the four gaps, the number, the pages, the state and the menu.
            width: row.width - 12 - 40 - no.width - weight.width - mark.width - commands.width
            anchors.verticalCenter: parent.verticalCenter
            spacing: 2

            Text {
                width: parent.width
                textFormat: Text.PlainText
                text: row.title
                color: row.missing ? Theme.alert : Theme.ink
                font.family: Theme.textFamily
                font.pixelSize: 15
                font.italic: !row.missing && row.title.length === 0
                elide: Text.ElideRight
            }

            Text {
                objectName: "volume-credits-" + row.entryId
                width: parent.width
                visible: row.credits.length > 0
                text: row.credits
                color: Theme.inkFaint
                font.family: Theme.textFamily
                font.pixelSize: 13
                elide: Text.ElideRight
                textFormat: Text.PlainText
            }
        }

        Text {
            id: weight

            textFormat: Text.PlainText
            text: row.webtoon ? row.readPercent : row.pages
            color: Theme.inkFaint
            font.family: Theme.textFamily
            font.pixelSize: 13
            anchors.verticalCenter: parent.verticalCenter
        }

        Row {
            id: mark

            spacing: 5
            anchors.verticalCenter: parent.verticalCenter

            Text {
                textFormat: Text.PlainText
                text: row.timesFinished
                color: Theme.inkFaint
                font.family: Theme.textFamily
                font.pixelSize: 11
                anchors.verticalCenter: parent.verticalCenter
            }

            // Written in full where the other two carry a ring: an empty cell at the end of a
            // line reads as an information that is missing, not as a state.
            Text {
                textFormat: Text.PlainText
                text: row.neverReadWord
                visible: row.state === Entries.State.NeverRead
                color: Theme.inkFaint
                font.family: Theme.textFamily
                font.pixelSize: 13
                anchors.verticalCenter: parent.verticalCenter
            }

            VolumeState {
                visible: row.state === Entries.State.InProgress || row.state === Entries.State.Read
                reading: row.state
                howFarRead: row.howFarRead
                anchors.verticalCenter: parent.verticalCenter
            }
        }

        // Last in the row, beside the state and never over it. Nothing to command on a file
        // that is not there, so a gap carries no menu — and keeps its width all the same, or
        // its own line would be laid out differently from every other.
        CommandMenu {
            id: commands

            webtoon: row.webtoon

            anchors.verticalCenter: parent.verticalCenter
            onAWash: true
            opacity: row.missing ? 0 : 1
            enabled: !row.missing
            seriesId: row.seriesId
            entryId: row.entryId
            fileName: row.fileName
            label: row.title
            chapters: row.chapters
            noun: row.noun
            onReimportAsked: row.reimportAsked()
            onChapterAsked: row.chapterAsked()
        }
    }
}
