// The three levels a series stacks, and what it weighs.
//
// The cover is a **fixed size**, and that is the whole arrangement: it holds the height, not
// the other way round. A series with less to say aligns its lines at the top and leaves space
// under them, so the tab bar starts at the same place for every series and for every tab —
// moving from Tomes to Description shifts nothing above it.

import QtQuick
import Leaf

Item {
    id: header

    required property string universe
    required property string work
    /// What the menu at the end of the title commands.
    required property string seriesId
    /// The other editions of the same work, for the menu the pill opens.
    required property var editions
    required property string edition
    required property string cover
    required property string makers
    required property string weights
    required property var genres
    required property string editionsLabel

    signal universeAsked()
    signal universeReimportAsked()
    signal editionsAddAsked()
    property string universeId: ""
    signal genreAsked(string genre)
    signal editionChosen(string seriesId)
    signal reimportAsked()
    /// « et N autres » pressed in the line of who made it.
    signal peopleAsked()

    /// The menu at the end of the title, opened without the pointer — from its own button,
    /// which takes the focus first: a popup gives the focus back to where it hangs, and
    /// opened from a tab or a volume it gave it to nothing, so the next key reached no stop.
    function showCommands() {
        if (!commands.visible)
            return
        commands.forceActiveFocus(Qt.OtherFocusReason)
        commands.show()
    }

    objectName: "series-header"
    // Sized for the header with the most to say. A series with less leaves room below rather
    // than pulling the tab bar up to meet it.
    implicitHeight: 208
    height: implicitHeight

    // The secondary button opens the same menu as the three dots, wherever on it it lands.
    TapHandler {
        acceptedButtons: Qt.RightButton
        gesturePolicy: TapHandler.ReleaseWithinBounds
        enabled: header.seriesId.length > 0
        onTapped: commands.show()
    }

    Row {
        anchors.fill: parent
        spacing: 22

        // Flush to the left edge: a cover is what one recognises first, and it has no reason
        // to sit indented behind empty space.
        Item {
            id: art

            width: 138
            height: header.implicitHeight

            CoverShadow {
                under: header.seriesId
            }

            RoundedCover {
                pictureName: "series-header-picture"
                anchors.fill: parent
                source: header.cover
            }

            CoverSkin { }
        }

        Column {
            width: parent.width - art.width - parent.spacing
            spacing: 3

            // The icon is part of the link, and so is the rule under it: the design draws
            // both inside one `.univers`, and a globe left outside the target was a piece of
            // the link one could not press.
            Item {
                id: universeName

                objectName: "series-universe"
                width: mark.width + 6 + name.implicitWidth
                height: name.implicitHeight + 5
                visible: header.universe.length > 0

                HoverHandler {
                    id: pointer

                    cursorShape: Qt.PointingHandCursor
                }

                TapHandler {
                    gesturePolicy: TapHandler.ReleaseWithinBounds
                    onTapped: header.universeAsked()
                }

                Accessible.role: Accessible.Link
                Accessible.name: header.universe
                Accessible.onPressAction: header.universeAsked()

                /// A stop of the page's walk — see `KeyWalk`.
                readonly property bool keyStop: true

                Keys.onPressed: event => {
                    if (event.key === Qt.Key_Space || event.key === Qt.Key_Return
                            || event.key === Qt.Key_Enter) {
                        header.universeAsked()
                        event.accepted = true
                    }
                }

                /// Lit by the keys alone, as every ring — see `FocusRing`.
                readonly property var cursor: Window.window ? Window.window.navigationCursor
                                                            : null
                readonly property bool keyed: universeName.activeFocus
                                              && !(cursor && cursor.pointerTookOver)

                LevelMark {
                    id: mark

                    level: 0
                    size: 17
                    anchors.verticalCenter: name.verticalCenter
                }

                Text {
                    id: name

                    anchors.left: mark.right
                    anchors.leftMargin: 6
                    textFormat: Text.PlainText
                    text: header.universe
                    color: pointer.hovered || universeName.keyed ? Theme.ink : Theme.inkSoft
                    font.family: Theme.textFamily
                    font.pixelSize: 14
                }

                // Under the words *and* under the icon: it is how a link says it is one
                // without borrowing the accent a command wears.
                //
                // The keys' focus is this same rule, thicker and accent: a ring round a short
                // link was a frame round a line of words, and the rule is already where a
                // link says it is one.
                Rectangle {
                    objectName: "series-universe-focus"
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: universeName.keyed ? 2 : 1
                    color: universeName.keyed ? Theme.accent
                                              : (pointer.hovered ? Theme.inkSoft : Theme.rule)
                }
            }

            // The name one has in mind, and the only thing in large. The three dots sit at
            // the end of it and are drawn always, not at the hover: there is one object on
            // this screen and one menu, which is not a wall of them.
            Item {
                width: parent.width
                height: title.implicitHeight

                Text {
                    id: title

                    anchors.left: parent.left
                    anchors.right: commands.left
                    anchors.rightMargin: 8
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: header.work
                    color: Theme.ink
                    font.family: Theme.displayFamily
                    font.pixelSize: 36
                    font.weight: Font.Bold
                    elide: Text.ElideRight
                }

                CommandMenu {
                    id: commands

                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    side: 32
                    glyphSide: 20
                    visible: header.seriesId.length > 0
                    seriesId: header.seriesId
                    webtoon: Series.webtoon
                    edition: header.edition.length > 0
                    label: header.work
                    universeId: header.universeId
                    universeName: header.universe
                    onReimportAsked: header.reimportAsked()
                    onUniverseReimportAsked: header.universeReimportAsked()
                    onEditionsAddAsked: header.editionsAddAsked()
                }
            }

            // Named plainly under the work, never folded into the title.
            Row {
                spacing: 8
                visible: header.edition.length > 0 || header.editionsLabel.length > 0

                Text {
                    textFormat: Text.PlainText
                    text: header.edition
                    color: Theme.ink
                    font.family: Theme.textFamily
                    font.pixelSize: 15
                    font.weight: Font.Medium
                    anchors.verticalCenter: parent.verticalCenter
                }

                EditionSwitch {
                    editions: header.editions
                    label: header.editionsLabel
                    anchors.verticalCenter: parent.verticalCenter
                    onChosen: seriesId => header.editionChosen(seriesId)
                }
            }

            Item { width: 1; height: 8 }

            Text {
                objectName: "series-makers"
                width: parent.width
                // Written for a rich text by `Series.description.makersLinked`, which escapes
                // the names.
                textFormat: Text.StyledText
                text: header.makers
                linkColor: Theme.accent
                onLinkActivated: header.peopleAsked()
                color: Theme.inkSoft
                font.family: Theme.textFamily
                font.pixelSize: 14
                elide: Text.ElideRight

                HoverHandler {
                    cursorShape: parent.hoveredLink.length > 0 ? Qt.PointingHandCursor
                                                               : Qt.ArrowCursor
                }
            }

            Text {
                width: parent.width
                textFormat: Text.PlainText
                text: header.weights
                color: Theme.inkFaint
                font.family: Theme.textFamily
                font.pixelSize: 14
                elide: Text.ElideRight
            }

            Item { width: 1; height: 8 }

            // Here and only here: they say at a glance what kind of book this is. The design
            // drew them again at the foot of the description, and on 23/10/2026 the owner
            // kept this one. See `GenrePill`.
            Flow {
                width: parent.width
                spacing: 6

                Repeater {
                    model: header.genres

                    GenrePill {
                        onAsked: genre => header.genreAsked(genre)
                    }
                }
            }

        }
    }
}
