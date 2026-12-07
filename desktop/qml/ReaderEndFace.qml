// The card the reader puts up when a chapter or a volume is done: what was finished, the one that
// follows drawn on its own picture, a button to read it, and the ways out.
//
// **One card for what the desktop used to draw twice**, a portrait card for the foot of a webtoon
// and a wide one for the end of a book, and it is the card the phone draws (`EndCard`): the same
// header, a picture of the next one under a wash, the pill that says what is done at the top left, a
// cross at the top right, « next » and its name at the foot of the header, then the button and the two
// quiet ways out. Its variants are *states*, not copies:
//
// - a **webtoon** passes `holdMs`: the line under the header shortens for the seconds the card stays,
//   and the cross is a stop of the keys, since the card comes by itself over a strip being read;
// - a **book** has no line, and the cross is left to Escape and « Rester », which the end card already
//   had as stops;
// - when **nothing follows** the header is only the pill over its wash and the one way out is the way back;
// - the **last of a series** loses « Rester » and the cross with it (spec 07): there is nowhere to stay.
//
// **It shows `Reader`'s state and decides nothing**; the three outcomes leave as signals for the view.
// **The picture may never arrive** (`RoundedCover` draws its paper under one that did not load), and
// **titles are server data drawn as text**: a ComicInfo can carry `<b>` or a bare `&`.
// **It follows the window as the dock does** (`Widths.scale`): every size is drawn for a window of 1280.

import QtQuick
import Leaf

Rectangle {
    id: face

    /// What the parts are found under: « reader-end » for a book, « reader-next-offer » for a webtoon.
    property string prefix: "reader-end"
    /// The room the window leaves; what does not fit scrolls inside, never off the screen.
    property real room: 100000
    /// How long the card stays, which the view's timer decides and this only draws. Nothing: no line.
    property int holdMs: 0
    /// Whether the line runs: the card is up and there is something to read.
    property bool counting: false
    /// Whether the cross is a stop of the keys.
    property bool crossTabbable: false
    readonly property bool followed: Reader.next.entryId !== undefined
    /// Written on a picture, which is any picture and darker only where the veil is.
    readonly property color onPicture: "#ffffff"
    readonly property int padding: Widths.scale.size(20)

    signal readNextRequested()
    signal backToSeriesRequested()
    /// The cross, « Rester » and Escape.
    signal stayRequested()

    /// The keys go back to the reader: a card that leaves with the focus on one of its buttons would
    /// leave it on something nobody sees, and no arrow would reach the page again.
    function letGoOfTheKeys() {
        close.focus = false
        go.focus = false
        back.focus = false
        stay.focus = false
    }

    /// The line starts again from full, for an offer that is made again while it is up.
    function restartCountdown() {
        // Off and on again through the binding that runs the line, and not `restart()`: the
        // animation's `running` is bound to `counting`, and a call that writes it by hand can
        // leave the binding behind, so that the line no longer stops with the card.
        face.restarting = true
        face.restarting = false
    }
    /// True for the instant `restartCountdown` takes to stop the line before it runs again.
    property bool restarting: false

    objectName: prefix + "-card"
    height: Math.min(column.height, face.room)
    radius: Widths.scale.size(Theme.cardRadius)
    color: Theme.surface
    border.color: Theme.rule
    border.width: 1
    antialiasing: true

    CardLift { level: CardLift.Modal }

    Flickable {
        objectName: face.prefix + "-sheet"
        anchors.fill: parent
        contentHeight: column.height
        clip: true
        interactive: column.height > face.height
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: column

            width: face.width

            // The header: the picture of what follows under a wash of the accent, darker where words stand.
            Item {
                id: header

                width: parent.width
                height: Widths.scale.size(face.followed ? 196 : 92)

                RoundedCover {
                    objectName: face.prefix + "-cover"
                    anchors.fill: parent
                    radius: face.radius
                    verticalAlignment: Image.AlignTop
                    // Only asked for while the card is up: `Reader.ahead` has already had it fetched.
                    source: face.visible && face.followed ? Reader.next.cover : ""
                }

                Rectangle {
                    anchors.fill: parent
                    radius: face.radius
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.35) }
                        GradientStop { position: 0.5; color: Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.45) }
                        GradientStop { position: 1.0; color: Theme.surface }
                    }
                }

                // Dark where the words stand, the pill at the top and the name at the foot.
                Rectangle {
                    anchors.fill: parent
                    radius: face.radius
                    visible: face.followed
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: Qt.rgba(0, 0, 0, 0.62) }
                        GradientStop { position: 0.35; color: Qt.rgba(0, 0, 0, 0.12) }
                        GradientStop { position: 0.5; color: Qt.rgba(0, 0, 0, 0.3) }
                        GradientStop { position: 1.0; color: Qt.rgba(0, 0, 0, 0.88) }
                    }
                }

                // The number of what follows, large and faint, at the right.
                Text {
                    objectName: face.prefix + "-number"
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.right: parent.right
                    anchors.rightMargin: Widths.scale.size(32)
                    visible: face.followed && text.length > 0
                    textFormat: Text.PlainText
                    text: face.followed ? Reader.next.number : ""
                    color: Qt.rgba(1, 1, 1, 0.18)
                    font.family: Theme.displayFamily
                    font.weight: Font.DemiBold
                    font.pixelSize: Widths.scale.title(44)
                }

                Rectangle {
                    id: pill

                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.margins: Widths.scale.size(16)
                    width: Math.min(done.x + done.width + Widths.scale.size(12), header.width - 2 * Widths.scale.size(16) - (close.visible ? close.width + Widths.scale.size(8) : 0))
                    height: Math.max(tick.height, done.contentHeight) + Widths.scale.size(12)
                    radius: Widths.scale.size(14)
                    color: Qt.rgba(0, 0, 0, 0.7)

                    Glyph {
                        id: tick

                        x: Widths.scale.size(12)
                        anchors.verticalCenter: parent.verticalCenter
                        side: Widths.scale.icon(16)
                        source: "assets/icons/check_circle.svg"
                        tint: Theme.accent
                    }

                    Text {
                        id: done

                        objectName: face.prefix + "-done"
                        x: tick.x + tick.width + Widths.scale.size(6)
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.min(implicitWidth, header.width - 2 * Widths.scale.size(16) - x - Widths.scale.size(12) - (close.visible ? close.width + Widths.scale.size(8) : 0))
                        text: Reader.ending
                        color: Theme.accent
                        elide: Text.ElideRight
                        font.family: Theme.textFamily
                        font.pixelSize: Widths.scale.body(13)
                        font.weight: Font.Medium
                        textFormat: Text.PlainText
                    }
                }

                IconButton {
                    id: close

                    objectName: face.prefix + "-close"
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.rightMargin: Widths.scale.size(12)
                    anchors.topMargin: Widths.scale.size(12)
                    width: Widths.scale.size(32)
                    height: width
                    // Only the last of a series loses it, as « Rester »: there is nowhere to stay.
                    visible: !Reader.lastOfSeries
                    glyph: "close"
                    side: Widths.scale.icon(16)
                    label: ReaderCaptions.closeNextOffer()
                    tint: face.onPicture
                    // Over a picture it carries its own dark, as the three dots on a cover do.
                    color: Qt.rgba(0, 0, 0, hovered ? 0.6 : 0.4)
                    activeFocusOnTab: face.crossTabbable && face.visible && face.followed && visible
                    onTriggered: face.stayRequested()
                }

                Column {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.leftMargin: face.padding
                    anchors.rightMargin: face.padding
                    anchors.bottomMargin: Widths.scale.size(12)
                    visible: face.followed

                    Text {
                        objectName: face.prefix + "-caption"
                        width: parent.width
                        textFormat: Text.PlainText
                        text: face.followed ? Reader.next.caption : ""
                        color: Qt.rgba(1, 1, 1, 0.92)
                        font.family: Theme.textFamily
                        font.pixelSize: Widths.scale.body(13)
                        elide: Text.ElideRight
                    }

                    Text {
                        objectName: face.prefix + "-title"
                        width: parent.width
                        textFormat: Text.PlainText
                        text: face.followed ? Reader.next.label : ""
                        color: face.onPicture
                        font.family: Theme.displayFamily
                        font.weight: Font.Bold
                        font.pixelSize: Widths.scale.title(26)
                        wrapMode: Text.Wrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                    }
                }
            }

            // The seconds the card stays, as a line that shortens. With the motion off nothing would move it,
            // and a full line that never shortens says the opposite of the truth: it is not drawn.
            Rectangle {
                id: track

                objectName: face.prefix + "-countdown-track"
                width: parent.width
                height: Widths.scale.size(3)
                color: Theme.rule
                visible: face.holdMs > 0 && Preferences.motion !== Preferences.Instant

                Rectangle {
                    id: line

                    objectName: face.prefix + "-countdown"
                    property real remaining: 1

                    height: parent.height
                    width: parent.width * line.remaining
                    color: Theme.accent

                    NumberAnimation {
                        id: countdown

                        target: line
                        property: "remaining"
                        from: 1
                        to: 0
                        duration: face.holdMs
                        running: face.counting && face.holdMs > 0 && !face.restarting
                    }
                }
            }

            Column {
                x: face.padding
                width: parent.width - 2 * face.padding
                topPadding: Widths.scale.size(16)
                bottomPadding: Widths.scale.size(10)
                spacing: Widths.scale.size(8)

                ActionButton {
                    id: go

                    objectName: face.prefix + "-go"
                    width: parent.width
                    visible: face.followed
                    label: face.followed ? Reader.next.action : ""
                    scaled: true
                    onTriggered: face.readNextRequested()

                    Glyph {
                        side: Widths.scale.icon(18)
                        source: "assets/icons/play_arrow.svg"
                        tint: Theme.onAccent
                    }
                }

                Row {
                    anchors.horizontalCenter: parent.horizontalCenter
                    spacing: Widths.scale.size(8)

                    LeafTextAction {
                        id: back

                        objectName: face.prefix + "-back"
                        // A stop, as the button above it is: Enter reached that one alone.
                        activeFocusOnTab: visible
                        label: ReaderCaptions.backToSeries
                        quiet: true
                        scaled: true
                        onTriggered: face.backToSeriesRequested()
                    }

                    LeafTextAction {
                        id: stay

                        objectName: face.prefix + "-stay"
                        activeFocusOnTab: visible
                        label: ReaderCaptions.stayHere
                        quiet: true
                        scaled: true
                        // Only the last volume loses it (spec 07): while the way on is out, or failed, nothing
                        // says that nothing follows.
                        visible: !Reader.lastOfSeries
                        onTriggered: face.stayRequested()
                    }
                }
            }
        }
    }
}
