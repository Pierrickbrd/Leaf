// The eight colours a personal library may wear, as a row of swatches.
//
// Reads `Theme.palettes`, so the swatches turn with the light and dark themes like every other
// token. The arrows walk the row and Space or Enter chooses, as the swatches of a profile do.

import QtQuick
import Leaf

Flow {
    id: row

    /// The id of the palette in force.
    property string chosen: ""
    signal picked(string id)

    spacing: 10

    Repeater {
        id: swatches

        model: Theme.palettes

        delegate: Item {
            id: swatch

            required property var modelData
            required property int index

            objectName: "palette-" + modelData.id
            width: 36
            height: 36
            activeFocusOnTab: row.chosen === modelData.id
            Accessible.role: Accessible.RadioButton
            Accessible.name: modelData.name
            Accessible.checkable: true
            Accessible.checked: row.chosen === modelData.id
            Accessible.onPressAction: row.picked(modelData.id)

            Rectangle {
                visible: row.chosen === swatch.modelData.id
                anchors.fill: parent
                radius: 12
                color: "transparent"
                border.color: swatch.modelData.accent
                border.width: 2
                antialiasing: true
            }

            Rectangle {
                anchors.centerIn: parent
                width: 28
                height: 28
                radius: 14
                color: swatch.modelData.accent
                antialiasing: true
            }

            Keys.onPressed: event => {
                const last = swatches.count - 1
                if (event.key === Qt.Key_Space || event.key === Qt.Key_Return
                        || event.key === Qt.Key_Enter) {
                    row.picked(swatch.modelData.id)
                } else if (event.key === Qt.Key_Left && swatch.index > 0) {
                    swatches.itemAt(swatch.index - 1).forceActiveFocus()
                } else if (event.key === Qt.Key_Right && swatch.index < last) {
                    swatches.itemAt(swatch.index + 1).forceActiveFocus()
                } else {
                    return
                }
                event.accepted = true
            }

            FocusRing {
                objectName: swatch.objectName + "-focus"
                cornerRadius: 12
            }

            HoverHandler { cursorShape: Qt.PointingHandCursor }
            TapHandler {
                gesturePolicy: TapHandler.ReleaseWithinBounds
                onTapped: row.picked(swatch.modelData.id)
            }
        }
    }
}
