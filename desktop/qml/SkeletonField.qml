// What every placeholder of the application shares: the wait before it appears, the breath,
// and the rule for less animation.
//
// Three screens each had their own shape of the answer, and two of them their own breath —
// 0.55 to 1 over 760 ms on the shelf, 0.45 to 0.8 over 900 on a series — which read as two
// different applications waiting. One rhythm, kept here, and a placeholder is a field of
// `SkeletonBlock`s that read its `pulse`.
//
// The wait is here too, for the same reason. On a server on this machine an answer lands in a
// few milliseconds, and a shape that flashes for four of them says something heavy happened
// where nothing did. `delay` is how long an answer may take before its absence is worth
// saying; until then the field is not drawn at all, and when `loading` ends it goes at once.
//
// Only ever `loading` when there is nothing to keep: a reader changing a filter keeps the
// shelf they had until its replacement lands, and never sees this.

import QtQuick
import Leaf

Item {
    id: field

    /// The data this stands in for is on its way and nothing on screen stands for it already.
    property bool loading: false
    /// Milliseconds an answer may take before its absence is drawn.
    property int delay: 200

    /// Between 0.55 and 1 while the field is on screen and the reader has not asked for less
    /// motion; at rest, at 1, otherwise. One value for the whole field and not one per block:
    /// twenty placeholders each pulsing for themselves make a Christmas tree.
    property real pulse: 1.0

    property bool waited: false

    visible: field.loading && field.waited

    onLoadingChanged: field.wait()
    Component.onCompleted: field.wait()

    function wait() {
        field.waited = false
        if (field.loading)
            later.restart()
        else
            later.stop()
    }

    Timer {
        id: later

        interval: field.delay
        onTriggered: field.waited = true
    }

    SequentialAnimation {
        running: field.visible && Preferences.motion !== Preferences.Instant
        loops: Animation.Infinite
        // Stopped by « Sans effet » half way down, the pulse stayed where it was: blocks held
        // at the dimmest for as long as the field was shown.
        onRunningChanged: if (!running) field.pulse = 1.0

        NumberAnimation {
            target: field
            property: "pulse"
            from: 0.55
            to: 1.0
            duration: 760
            easing.type: Easing.InOutSine
        }

        NumberAnimation {
            target: field
            property: "pulse"
            from: 1.0
            to: 0.55
            duration: 760
            easing.type: Easing.InOutSine
        }
    }
}
