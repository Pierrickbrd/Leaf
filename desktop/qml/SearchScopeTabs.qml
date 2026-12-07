// The three permanent search scopes: overview, series and files with their exact counts.
//
// A `PageStrip`, as the settings' tabs and the filters are: on 23/10/2026 these pills stood
// 9 pixels under the bar, a literal, where the « Reprendre » card on the shelf beside them
// stood 16, and the two screens started at different heights.

import QtQuick
import Leaf

PageStrip {
    id: tabs

    required property NavigationCursor navigationCursor
    property int currentIndex: 0

    signal selected(int index)
    signal wentPast(bool forward)

    objectName: "search-scope-tabs"

    readonly property var choices: [
        { "name": "overview", "label": Captions.overviewLabel },
        { "name": "series", "label": Captions.seriesHeading },
        { "name": "files", "label": Captions.filesHeading }
    ]

    function tabAt(position) {
        return tabRepeater.itemAt(position)
    }

    function takeFocus(forward) {
        const position = forward ? 0 : choices.length - 1
        const target = tabAt(position)
        if (!target)
            return false
        navigationCursor.useKeyboard(tabs, position)
        target.forceActiveFocus(forward ? Qt.TabFocusReason : Qt.BacktabFocusReason)
        return true
    }

    function move(key, modifiers) {
        let here = navigationCursor.region === tabs ? navigationCursor.index : currentIndex
        const back = key === Qt.Key_Left || key === Qt.Key_Up
                || key === Qt.Key_Backtab
                || (key === Qt.Key_Tab && (modifiers & Qt.ShiftModifier))
        const on = key === Qt.Key_Right || key === Qt.Key_Down || key === Qt.Key_Tab
        if (!back && !on)
            return false

        const leaves = key === Qt.Key_Up || key === Qt.Key_Down
        const next = here + (on ? 1 : -1)
        if (leaves || next < 0 || next >= choices.length) {
            navigationCursor.clear(tabs)
            wentPast(on)
            return true
        }
        navigationCursor.useKeyboard(tabs, next)
        tabAt(next).forceActiveFocus(on ? Qt.TabFocusReason : Qt.BacktabFocusReason)
        return true
    }

    Keys.onPressed: event => event.accepted = move(event.key, event.modifiers)

    Connections {
        target: tabs.navigationCursor

        function onNavigationKeyRequested(owner, key, modifiers) {
            if (owner === tabs)
                tabs.move(key, modifiers)
        }

        function onResetRequested(owner) {
            if (owner === tabs)
                tabs.navigationCursor.clear(tabs)
        }
    }

    Row {
        height: 34
        spacing: Widths.space.pill

        Repeater {
            id: tabRepeater
            model: tabs.choices

            delegate: PageTab {
                id: tab

                required property int index
                required property var modelData

                objectName: "search-tab-" + modelData.name
                label: modelData.label
                chosen: tabs.currentIndex === index
                activeFocusOnTab: false
                ringShown: tab.activeFocus
                           && tabs.navigationCursor.mode === tabs.navigationCursor.keyboardMode
                           && tabs.navigationCursor.region === tabs
                onActivated: tabs.selected(tab.index)
                onActiveFocusChanged: {
                    if (activeFocus)
                        tabs.navigationCursor.useKeyboard(tabs, index)
                }
                onTapped: {
                    tab.forceActiveFocus(Qt.MouseFocusReason)
                    tabs.navigationCursor.usePointer(tabs, index)
                    tabs.selected(index)
                }
            }
        }
    }
}
