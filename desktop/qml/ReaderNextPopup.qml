// What a webtoon offers at the foot of a chapter: the next one, for fifteen seconds.
//
// A strip does not run on into the next chapter — two chapters are two files, each with its
// own place kept — so the foot of a chapter brings the card of `ReaderEndFace` over a veil, fading
// in, with the chapter that follows on its own picture and one button to read it, and it goes by itself
// after fifteen seconds. It is the card the phone draws and the book's end card draws: one design, and
// the line under its header, which shortens for the fifteen seconds, is what says it will go by itself
// (decision of 24/11/2026, taken back on 07/12/2026: a card for the book and another for the strip
// were two designs of the same thing). The next chapter's first pages are already fetched by then
// (`Reader.ahead`): it opens on pages that are there. With nothing after, it is the book's end card
// that comes, with its way back.
//
// **A reader can put it away**, with its cross, « Rester » or Escape, and it does not come back for
// the rest of this chapter — whoever scrolls up and down again at its foot had said no once. That is
// the view's to remember (`closeRequested`), since it lives and dies with the chapter open; here the
// card only says it was asked to.
//
// **It shows `Reader.next` and decides nothing**: the button is a signal for the view. The veil lets
// the wheel through, so that scrolling back up is still how a reader leaves it.

import QtQuick
import Leaf

Item {
    id: offer

    /// Up: the view says when, and puts it away.
    property bool shown: false
    /// How long it stays up, which the view's timer decides and this only draws. Not given a
    /// default of its own: fifteen seconds written here as well as on the timer were two
    /// numbers that had to agree.
    required property int holdMs
    readonly property bool followed: Reader.next.entryId !== undefined

    signal readNextRequested()
    signal backToSeriesRequested()
    /// The cross, « Rester » or Escape: put away for as long as this chapter is open.
    signal closeRequested()

    /// The keys go back to the reader. A card that leaves with the focus on one of its buttons
    /// would leave it on something nobody sees, and no arrow would reach the strip again.
    function letGoOfTheKeys() {
        face.letGoOfTheKeys()
    }

    /// The line starts again from full, for an offer that is made again while it is up.
    function restartCountdown() {
        face.restartCountdown()
    }

    objectName: "reader-next-offer"
    opacity: offer.shown && offer.followed ? 1 : 0
    visible: opacity > 0

    Behavior on opacity {
        enabled: Preferences.motion !== Preferences.Instant

        NumberAnimation {
            duration: 260
            easing.type: Easing.OutCubic
        }
    }

    ReaderVeil { }

    ReaderEndFace {
        id: face

        prefix: "reader-next-offer"
        holdMs: offer.holdMs
        counting: offer.shown && offer.followed
        crossTabbable: true
        x: Math.round((offer.width - face.width) / 2)
        y: Math.round((offer.height - face.height) / 2)
        width: Math.min(offer.width - 32, Widths.scale.column(380))
        room: offer.height - 32
        onReadNextRequested: offer.readNextRequested()
        onBackToSeriesRequested: offer.backToSeriesRequested()
        onStayRequested: offer.closeRequested()
    }
}
