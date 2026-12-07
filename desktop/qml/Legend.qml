// A small caption in capitals, over a list or a column of the checking frame: « Arc »,
// « Numéro », the title of the rail and of the list.
//
// Written once because six places typed the same eleven-pixel, demi-bold, spaced capitals, and
// two of them (the windows of the arcs and of the chapters) had left the letter spacing out of
// the scale the other four followed.

import QtQuick
import Leaf

Text {
    textFormat: Text.PlainText
    color: Theme.inkSoft
    font.family: Theme.textFamily
    font.pixelSize: Widths.scale.caption(11)
    font.weight: Font.DemiBold
    font.capitalization: Font.AllUppercase
    font.letterSpacing: Widths.scale.letters(0.6)
}
