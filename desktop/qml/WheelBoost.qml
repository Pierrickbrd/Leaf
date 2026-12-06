// The wheel and the touchpad of every list that scrolls, a little faster than Qt's own step.
//
// Qt moves a Flickable by a few lines of text per notch of a wheel and by exactly the distance
// two fingers send on a touchpad; on a shelf of forty rows that is twenty notches or three long
// swipes to reach the bottom. A notch is here 180 pixels, glided over 140 milliseconds, and a
// touchpad travels 1.8 times what it sent, with no glide — its own motion is already continuous
// and a glide on top of it would fight the fingers. Every scroll of the application outside the
// reader goes through this one component, so that no page scrolls at a speed of its own.
//
// Only while the list overflows: one that fits would otherwise take the wheel and keep it from
// the page under it.

import QtQuick
import Leaf

WheelHandler {
    id: boost

    required property Flickable flickable

    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
    orientation: Qt.Vertical
    enabled: boost.flickable.contentHeight > boost.flickable.height

    property NumberAnimation glide: NumberAnimation {
        target: boost.flickable
        property: "contentY"
        easing.type: Easing.OutCubic
    }

    onWheel: event => {
        const list = boost.flickable
        const top = list.originY - list.topMargin
        const bottom = Math.max(top, list.originY + list.contentHeight - list.height + list.bottomMargin)
        list.cancelFlick()
        if (event.pixelDelta.y !== 0) {
            boost.glide.stop()
            list.contentY = Math.max(top, Math.min(bottom, list.contentY - event.pixelDelta.y * 1.8))
            return
        }
        const from = boost.glide.running ? boost.glide.to : list.contentY
        boost.glide.stop()
        boost.glide.from = list.contentY
        boost.glide.to = Math.max(top, Math.min(bottom, from - event.angleDelta.y * 1.5))
        boost.glide.duration = Preferences.motion === Preferences.Instant ? 0 : 140
        boost.glide.start()
    }
}
