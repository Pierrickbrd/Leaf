// A popup's going out: its opacity from 1 to 0 in 80 ms, shorter than `FadeIn` because what is
// leaving is no longer in the way. None of it under « Sans effet ».

import QtQuick
import Leaf

Transition {
    NumberAnimation {
        property: "opacity"
        from: 1
        to: 0
        duration: Preferences.motion === Preferences.Instant ? 0 : 80
    }
}
