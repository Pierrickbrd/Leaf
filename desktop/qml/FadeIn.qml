// A popup's coming in: its opacity from 0 to 1 in 110 ms, none of it under « Sans effet ».
//
// The menu, the filter panel and the import window each wrote this transition, with the same
// two numbers; `FadeOut` is its other half.

import QtQuick
import Leaf

Transition {
    NumberAnimation {
        property: "opacity"
        from: 0
        to: 1
        duration: Preferences.motion === Preferences.Instant ? 0 : 110
    }
}
