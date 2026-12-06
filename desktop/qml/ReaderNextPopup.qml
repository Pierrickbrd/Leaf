// What a webtoon offers at the foot of a chapter: the next one, for fifteen seconds.
//
// A strip does not run on into the next chapter — two chapters are two files, each with its
// own place kept — and the book's end card, a veil and a card over the whole screen, was
// heavier than a strip read in one long scroll asks for (decision of 24/11/2026). So the foot
// of a chapter brings a small card at the middle of the screen, fading in, with the chapter
// that follows and one button to read it, and it goes by itself after fifteen seconds. The next
// chapter's first pages are already fetched by then (`Reader.ahead`): it opens on pages that
// are there. With nothing after, it is the book's end card that comes, with its way back.
//
// Drawn as a portrait card on the next chapter's own picture (the mockup of 29/11/2026): its
// number at the top, the play button at the middle of the foot with « Chapitre suivant »
// under it, and a line that shortens for the fifteen seconds it stays. The line is what says the
// card will go by itself; nothing else on it moves.
//
// **A reader can put it away**, with its cross or with Escape, and it does not come back for
// the rest of this chapter — whoever scrolls up and down again at its foot had said no once.
// That is the view's to remember (`closeRequested`), since it lives and dies with the chapter
// open; here the card only says it was asked to.
//
// **It shows `Reader.next` and decides nothing**: the button is a signal for the view.

import QtQuick
import Leaf

Item {
    id: offer

    /// Up: the view says when, and puts it away.
    property bool shown: false
    /// How long it stays up, which the view's timer decides and this only draws.
    property int holdMs: 15000
    readonly property bool followed: Reader.next.entryId !== undefined
    /// Written on the picture, which is any picture and darker only where the veil is.
    readonly property color onPicture: "#ffffff"

    signal readNextRequested()
    /// The cross, or Escape: put away for as long as this chapter is open.
    signal closeRequested()

    /// The keys go back to the reader. A card that leaves with the focus on one of its buttons
    /// would leave it on something nobody sees, and no arrow would reach the strip again.
    function letGoOfTheKeys() {
        close.focus = false
        go.focus = false
    }

    /// The line starts again from full, for an offer that is made again while it is up.
    function restartCountdown() {
        countdown.restart()
    }

    objectName: "reader-next-offer"
    width: Widths.scale.size(186)
    height: Widths.scale.size(294)
    opacity: offer.shown && offer.followed ? 1 : 0
    visible: opacity > 0

    Behavior on opacity {
        enabled: Preferences.motion !== Preferences.Instant

        NumberAnimation {
            duration: 260
            easing.type: Easing.OutCubic
        }
    }

    Rectangle {
        id: face

        anchors.fill: parent
        radius: Widths.scale.size(16)
        color: Theme.surface

        CardLift {
            level: CardLift.Bubble
        }

        // The picture of the chapter that follows, over the whole card. It may never arrive
        // (the server can have none for a file): the paper under it is what is then drawn.
        RoundedCover {
            objectName: "reader-next-offer-cover"
            anchors.fill: parent
            radius: face.radius
            source: offer.visible && offer.followed ? Reader.next.cover : ""
        }

        CoverSkin {
            radius: face.radius
        }

        // Dark where the words stand, the top for the number and the foot for the button, so
        // they read on a pale picture as on a dark one.
        Rectangle {
            anchors.fill: parent
            radius: face.radius
            gradient: Gradient {
                GradientStop { position: 0.0; color: Qt.rgba(12 / 255, 16 / 255, 14 / 255, 0.46) }
                GradientStop { position: 0.42; color: Qt.rgba(12 / 255, 16 / 255, 14 / 255, 0.08) }
                GradientStop { position: 1.0; color: Qt.rgba(12 / 255, 16 / 255, 14 / 255, 0.82) }
            }
        }

        Text {
            objectName: "reader-next-offer-number"
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.leftMargin: Widths.scale.size(16)
            anchors.topMargin: Widths.scale.size(12)
            visible: text.length > 0
            textFormat: Text.PlainText
            text: offer.followed ? Reader.next.number : ""
            color: offer.onPicture
            font.family: Theme.displayFamily
            font.weight: Font.DemiBold
            font.pixelSize: Widths.scale.title(33)
        }

        IconButton {
            id: close

            objectName: "reader-next-offer-close"
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.rightMargin: Widths.scale.size(10)
            anchors.topMargin: Widths.scale.size(10)
            width: Widths.scale.size(28)
            height: width
            glyph: "close"
            side: Widths.scale.icon(14)
            label: ReaderCaptions.closeNextOffer()
            tint: offer.onPicture
            // Over a picture it carries its own dark, as the three dots on a cover do.
            color: Qt.rgba(12 / 255, 16 / 255, 14 / 255, hovered ? 0.86 : 0.64)
            activeFocusOnTab: offer.visible && offer.followed
            onTriggered: offer.closeRequested()
        }

        Column {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Widths.scale.size(30)
            spacing: Widths.scale.size(10)

            Rectangle {
                id: go

                objectName: "reader-next-offer-go"
                anchors.horizontalCenter: parent.horizontalCenter
                width: Widths.scale.size(60)
                height: width
                radius: width / 2
                color: Theme.accent
                activeFocusOnTab: offer.visible && offer.followed

                Accessible.role: Accessible.Button
                Accessible.name: offer.followed ? Reader.next.action : ""
                Accessible.onPressAction: offer.readNextRequested()

                Keys.onPressed: event => {
                    if (event.key === Qt.Key_Space || event.key === Qt.Key_Return
                            || event.key === Qt.Key_Enter) {
                        // Once for a key held down, as `ActionButton`.
                        if (!event.isAutoRepeat)
                            offer.readNextRequested()
                        event.accepted = true
                    }
                }

                FocusRing {
                    objectName: "reader-next-offer-go-focus"
                    cornerRadius: go.radius
                }

                HoverHandler {
                    cursorShape: Qt.PointingHandCursor
                }

                TapHandler {
                    gesturePolicy: TapHandler.ReleaseWithinBounds
                    onTapped: offer.readNextRequested()
                }

                Glyph {
                    anchors.centerIn: parent
                    side: Widths.scale.icon(30)
                    source: "assets/icons/play_arrow_filled.svg"
                    tint: Theme.onAccent
                }
            }

            Text {
                objectName: "reader-next-offer-title"
                anchors.horizontalCenter: parent.horizontalCenter
                textFormat: Text.PlainText
                text: offer.followed ? Reader.next.caption : ""
                color: offer.onPicture
                font.family: Theme.textFamily
                font.weight: Font.Medium
                font.pixelSize: Widths.scale.body(18)
            }
        }

        // The fifteen seconds, as a line that shortens. With the motion off nothing would move it,
        // and a full line that never shortens says the opposite of the truth: it is not drawn.
        Rectangle {
            id: line

            objectName: "reader-next-offer-countdown"
            property real remaining: 1

            anchors.left: parent.left
            anchors.bottom: parent.bottom
            anchors.leftMargin: Widths.scale.size(16)
            anchors.bottomMargin: Widths.scale.size(14)
            visible: Preferences.motion !== Preferences.Instant
            width: (face.width - 2 * Widths.scale.size(16)) * line.remaining
            height: Widths.scale.size(5)
            radius: height / 2
            color: Theme.accent

            NumberAnimation {
                id: countdown

                target: line
                property: "remaining"
                from: 1
                to: 0
                duration: offer.holdMs
                running: offer.shown && offer.followed
            }
        }
    }
}
