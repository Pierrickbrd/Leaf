// One genre of a series, and the way to every other series that has it.
//
// Drawn in the series' header, where it says at a glance what kind of book this is. It was
// drawn at the foot of the description too, until one place was chosen on 23/10/2026;
// written once here because the two were the same rectangle copied, and only one of them
// would have learned to be pressed.
//
// Pressed, it does what the universe above it does: the shelf, narrowed to that one genre.
// It answers the pointer the way a filter chip does — see `Pill` — and is never lit: it
// selects nothing where it stands.

import QtQuick
import Leaf

Pill {
    id: genre

    required property string modelData

    signal asked(string genre)

    objectName: "genre-" + modelData
    label: modelData
    textSize: 12
    padding: 11
    height: 25
    onPressed: genre.asked(genre.modelData)

    Accessible.role: Accessible.Link

    /// A stop of the page's walk — see `KeyWalk`.
    readonly property bool keyStop: true
}
