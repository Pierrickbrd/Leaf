// The title of a sheet of the checking frame, and its aside on the title's baseline: a caption
// beside a heading.
//
// The sheet of a volume or a series and the sheet of a group of them each drew these two
// texts, line for line.

import QtQuick
import Leaf

Item {
    id: heading

    property string title: ""
    property string aside: ""
    /// The names the two texts are found by.
    property string titleName: ""
    property string asideName: ""

    height: titleText.implicitHeight

    Text {
        id: titleText

        objectName: heading.titleName
        anchors.left: parent.left
        anchors.right: asideText.left
        anchors.rightMargin: Widths.space.label
        anchors.top: parent.top
        text: heading.title
        textFormat: Text.PlainText
        color: Theme.ink
        font.family: Theme.displayFamily
        font.pixelSize: Widths.scale.title(26)
        font.weight: Font.DemiBold
        elide: Text.ElideRight
    }

    Text {
        id: asideText

        objectName: heading.asideName
        anchors.right: parent.right
        anchors.baseline: titleText.baseline
        width: Math.min(implicitWidth, heading.width * 0.55)
        text: heading.aside
        textFormat: Text.PlainText
        color: Theme.inkSoft
        font.family: Theme.textFamily
        font.pixelSize: Widths.scale.caption(12)
        horizontalAlignment: Text.AlignRight
        elide: Text.ElideRight
    }
}
