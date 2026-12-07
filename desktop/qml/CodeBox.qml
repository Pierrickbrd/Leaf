// The box a profile's code is typed in: hidden as it goes, a stop of the keys, and the
// length a code can be.
//
// Six boxes (the code asked, the one to make and its twin, the one of the recovery card, and
// the two of the recovery window) each wrote the password echo, the tab stop and the « 8 » of
// the longest code, and some also the « 4 » of the shortest: a rule the server states, held in
// eight places of the client and one change from being held in seven.

import QtQuick
import Leaf

LeafField {
    id: box

    /// The shortest and the longest a code can be, which the server holds to.
    readonly property int shortest: 4
    readonly property int longest: 8
    /// Long enough to be a code: fewer characters is not one.
    readonly property bool longEnough: box.length >= box.shortest

    activeFocusOnTab: true
    echoMode: TextInput.Password
    maximumLength: box.longest
}
