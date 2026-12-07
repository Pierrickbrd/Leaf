// The shell: the paper, the window width shared with every screen, and the Loader that
// navigation will drive. The shelf is its first real destination; later screens replace only
// the Loader's source rather than restructuring the window around themselves.

import QtQuick
import QtQuick.Controls
import Leaf

ApplicationWindow {
    id: window

    readonly property alias navigationCursor: appNavigationCursor
    /// Whatever the page is showing: the Loader's screen when there is one, the shelf
    /// underneath it otherwise. The shelf is no longer the Loader's business, so nothing
    /// may ask the Loader what is on screen.
    readonly property var showing: Navigation.destination === Navigation.Series && seriesHolder.item
                                   ? seriesHolder.item : (screen.item ? screen.item : shelf)
    /// Set when something changed the wall, or its counts, while the wall was not on screen,
    /// and answered on the way back. Held here rather than on `Shelf`, because it is not a
    /// fact about the library: it is a fact about what is drawn over it.
    property bool shelfIsStale: false
    /// A line of an import landed while its window was open: the wall is asked for it, as an
    /// arrival, when the window is shut.
    property bool arrivalsWaiting: false
    property bool countsAreStale: false
    /// A scan or an import came while the series page was hidden under another screen: what it
    /// held is asked again when it comes back.
    property bool seriesIsStale: false
    /// The name of the stop the keys last held on the series page, for the page to be given it
    /// back when it is shown again: kept alive under the settings, it stands where it was left,
    /// and the keys went to its first stop and scrolled it to the top to show it.
    property string seriesKeysOn: ""
    /// The reader is on screen. Kept rather than read from `Navigation` because leaving it is
    /// a change of its own — the book closed, what it recorded drawn — and by the time
    /// `Navigation` says where it went it no longer says where it was.
    property bool reading: false
    /// A position was recorded while the reader was up, and the band and the volumes' states
    /// behind it have not been asked for since: nobody is looking at them until it closes.
    property bool readingMoved: false
    /// The window was closed with a page still held by the reader's delay, and waits for the
    /// write that close sent; see `onClosing`.
    property bool closingAfterWrite: false
    /// The window was closed from inside the personal library: the lock is sent first and the
    /// window waits for its answer — kept open on the server, the library would stay unlocked
    /// for thirty minutes after the application was gone.
    property bool closingAfterLock: false

    // Closed less than a second after a page was turned, the window waits for that page to
    // be written (spec §08). The write was left to the reader's destructor, which runs once
    // the event loop has stopped: the request was queued and never left. So the close is put
    // off until the server answered — kept or refused — and `closeCeiling` is a ceiling on a
    // server that does not answer, not the way to know the write went.
    onClosing: close => {
        if (!window.closingAfterLock && Libraries.inPersonal && !Libraries.held) {
            window.closingAfterLock = true
            Libraries.leave()
            close.accepted = false
            closeCeiling.start()
            return
        }
        // How it stood, for the next time: a window that opened at 1100 × 760 whatever the
        // reader had made of it was one to resize at every start.
        Preferences.rememberWindow(window.width, window.height,
                                   window.visibility === Window.Maximized)
        if (window.closingAfterWrite || !window.reading || !Reader.close())
            return
        close.accepted = false
        window.closingAfterWrite = true
        closeCeiling.start()
    }

    // A server that does not answer must not keep the window open: it locks by itself in thirty
    // minutes, and a page it did not acknowledge is only a position. One ceiling for both waits —
    // the lock's answer, then the last page's — because they were two timers of the same length
    // doing the same thing, and the second `start()` of one restarts it, which gives the write
    // its whole delay when a second close arrives while the lock is still awaited.
    Timer {
        id: closeCeiling

        interval: 1500
        onTriggered: window.close()
    }

    Connections {
        target: Libraries

        function onLeft() {
            if (window.closingAfterLock) {
                closeCeiling.stop()
                window.close()
            }
        }

        // Which library is on screen changed, or the common one finished opening: everything drawn
        // was asked of the other, or asked of nothing.
        function onSwitched() {
            window.readAsAnotherProfile()
        }

        function onPersonalOpened() {
            window.refreshAll()
            Changes.restart()
        }

        function onCommonOpened() {
            window.refreshAll()
            Profiles.ask()
            Changes.restart()
        }

        // Thirty minutes without a sign, and the server closed it: said, because the reader may
        // be anywhere in the window, and offered the way back.
        function onLockedByServer() {
            Warnings.personalLocked()
        }
    }

    /// What a recorded position changes besides the series itself, which `Library` already
    /// follows: where to resume, and the state of the volume on the series page. The same
    /// two the menu's marks ask for, and only for the series that page holds.
    function showWhatReadingMoved(seriesId) {
        if (seriesId.length > 0 && seriesId === Series.identifier)
            Entries.refreshProgress()
        Resume.reload()
    }

    /// « Qui lit ? » is over the window.
    property bool whoReadsOpen: false
    // Back where it was opened from, so that a keyboard reader is not left on nothing.
    onWhoReadsOpenChanged: {
        if (!whoReadsOpen)
            appBar.takeFocusOnSquare()
    }
    /// The launch, and any moment after it, asking who reads: a device whose profile was
    /// deleted elsewhere learns it from whichever request met the refusal first, and the
    /// screen opens there rather than at the next start.
    readonly property bool mustAskWhoReads: Profiles.asksWhoReads
    onMustAskWhoReadsChanged: {
        if (mustAskWhoReads)
            window.whoReadsOpen = true
    }
    /// Watched apart: a device already asked at launch is not asked again by `asksWhoReads`,
    /// which stays true — and that is exactly the device whose profile can be deleted next.
    readonly property bool mustChooseWhoReads: Profiles.choosing
    onMustChooseWhoReadsChanged: {
        if (mustChooseWhoReads)
            window.whoReadsOpen = true
    }
    /// Who reads is asked once there is a library to ask it of: before, there is no server.
    readonly property bool linked: Settings.loaded && Settings.configured
    onLinkedChanged: {
        if (linked) {
            Profiles.ask()
            Libraries.refresh()
            // Which release the server is, once a run, for the bubble that says it must be
            // updated; and the latest release, if the reader allows asking GitHub.
            Health.ask()
            Updates.ask()
        }
    }

    /// **What an action changed is asked for, and nothing else.** A mark or a deletion names
    /// its series, and `Library` asks for that one series and hands it to every model drawing
    /// it — the shelf changes one tile, the counts move by one where they can. The two below
    /// are for what names nothing: a scan, an import, a series that has to change place.
    ///
    /// Each is asked where somebody is looking and marked out of date where nobody is: asked
    /// for at every change it would be libraries nobody looked at, and never asked for it
    /// would go on saying « 4 lus » under a tile whose fifth was just marked.
    ///
    /// While the import window is open the wall is not asked at all: it is behind the window, and
    /// what an import brought (a scan answering, a line landing) would be put on it where nobody
    /// can see it come. It is asked once the window is shut, as an arrival.
    function refreshTheShelf(arrival = false) {
        if (importDialog.visible)
            window.arrivalsWaiting = true
        else if (Navigation.destination !== Navigation.Shelf)
            window.shelfIsStale = true
        else if (arrival)
            Shelf.refreshForArrivals()
        else
            Shelf.refresh()
    }
    /// The pills' numbers, which only the shelf draws. « Terminées 1 » stayed at one after a
    /// series was marked read: they were asked for once, when the row appeared, and never
    /// again.
    function refreshTheCounts() {
        if (Navigation.destination === Navigation.Shelf)
            Filters.refresh()
        else
            window.countsAreStale = true
    }
    /// Everything a change that names nothing may have moved: the wall, its counts, the band,
    /// and the page of a series if one is open.
    function refreshAll(arrival = false) {
        window.refreshTheShelf(arrival)
        window.refreshTheCounts()
        Resume.reload()
        if (Series.identifier.length === 0)
            return
        if (Navigation.destination === Navigation.Series) {
            Series.reload()
            Entries.reload()
        } else {
            window.seriesIsStale = true
        }
    }

    /// Another profile reads now, and everything on screen was listed for the one before: the
    /// server shows each profile only what it may see, so a wall, a page, a search or a band
    /// kept across the change would show the next profile what was never listed to it. Back
    /// to the shelf, and every model asked again by the paths that already ask it.
    /// « Qui lit ? », but not from inside the personal library without asking: another profile
    /// reading is another person at the screen, and the library is locked on the way out.
    function askWhoReads() {
        if (Libraries.inPersonal)
            leaveDialog.open()
        else
            window.whoReadsOpen = true
    }

    /// The padlock, and Ctrl+Maj+L: leave the personal library when in it, otherwise ask the
    /// window that fits where it stands — its creation, or its password.
    function togglePersonal() {
        if (!Libraries.available || Libraries.held)
            return
        if (Libraries.inPersonal)
            Libraries.leave()
        else if (Libraries.personalState === "absent")
            personalDialog.ask("create")
        else if (Libraries.personalState !== "suspended")
            personalDialog.ask("unlock")
    }

    function readAsAnotherProfile() {
        window.whoReadsOpen = false
        // The series page forgets what it held on its way out (`Navigation.onChanged`).
        while (Navigation.canGoBack)
            Navigation.back()
        // The question typed and the pills lit belonged to the other profile's shelf, and so
        // did the tiles kept until an answer — covers and all.
        Shelf.startOver()
        Entries.dropCache()
        Filters.reload()
        Resume.forget()
        Resume.reload()
        window.shelfIsStale = false
        window.countsAreStale = false
        // The reading counter is this profile's own, and the library may be another: what was
        // held belonged to the one left.
        Changes.restart()
    }

    /// The code window, for `target` (a profile of `Profiles.list`) or for adding one
    /// (`mode` « add », no target). Opened here so that « Qui lit ? » and the settings ask it
    /// the same way. « Retenir » is read now, as « Qui lit ? » would have sent it.
    function askForCode(target, mode) {
        codeDialog.ask(target, mode, mode === "switch" && whoReads.keeps(target))
    }

    /// The profile window: `mode` « new », « self » or « edit », `profile` the one edited.
    /// `principalCode` is the code typed in the code window before adding from another
    /// profile: the server checks it with the profile it creates, not before.
    function openProfileDialog(mode, profile, principalCode) {
        profileDialog.show(mode, profile, principalCode ?? "")
    }

    /// « Supprimer X ? », for a profile of `Profiles.list` other than the principal and one's
    /// own — the settings do not offer it for those, and the server refuses them anyway.
    function removeProfile(profile) {
        profileRemoval.ask(profile)
    }

    /// Réglages › Profils: handed with the destination, or straight to the screen already open.
    function openProfileSettings() {
        window.whoReadsOpen = false
        if (Navigation.destination !== Navigation.Settings)
            Navigation.open(Navigation.Settings, { section: "profiles" })
        else
            screen.item.section = "profiles"
    }

    function belongsTo(owner, item) {
        let candidate = item
        while (candidate) {
            if (candidate === owner)
                return true
            candidate = candidate.parent
        }
        return false
    }

    /// A Loader that draws a screen: the keys can be left on it when the screen it held went,
    /// and it is no stop.
    function isAHolder(item) {
        return item === screen || item === seriesHolder
    }

    function clearNavigation() {
        appNavigationCursor.reset()
    }

    /// Hands the focus from the bar to whatever the Loader is showing, by its first stop
    /// going forward and its last coming back. A screen that cannot take it — an empty shelf
    /// has nothing to focus — sends it straight round to the other end of the bar.
    function moveIntoScreen(forward) {
        appNavigationCursor.beginKeyboard(forward)
        const view = window.showing
        if (view && view.takeFocus && view.takeFocus(forward))
            return
        appBar.takeFocus(!forward)
    }

    /// And back out of it, wrapping: past the last cover is the bar's first stop, before the
    /// band is the bar's last — with the bubbles, when there are any, between the end of the
    /// screen and the bar.
    function leaveScreen(forward) {
        appNavigationCursor.beginKeyboard(forward)
        if (forward && toastWalk.take(true))
            return
        appBar.takeFocus(forward)
    }

    /// Out of the bar: into the screen going forward; coming back, into the bubbles first.
    function leaveBar(forward) {
        if (!forward && toastWalk.take(false)) {
            appNavigationCursor.beginKeyboard(false)
            return
        }
        moveIntoScreen(forward)
    }

    function returnFocusToPage() {
        clearNavigation()
        navigationStart.forceActiveFocus(Qt.MouseFocusReason)
    }

    /// Where the keys stand once another page is shown. Nothing moved them: a series opened
    /// from the results of a search left the focus in the search field, which the series
    /// page hides, and Tab went from it to the bar and stayed there — nothing on the page was
    /// reached (25/10/2026). A focus still on something shown — the search field `/`
    /// brought back, a field the page focused itself — is left alone.
    ///
    /// Arrived at by the keys, the page is entered by its first stop, ringed; by the hand, the
    /// focus waits at the start of the page and the first Tab begins at the bar, as after a
    /// click on bare paper. Back on the shelf by the keys, the keys find the cover they left.
    ///
    /// The Loader that draws the page is one of the places the focus can be left on, and one that
    /// is no stop: the page it held, destroyed while the keys were in it, hands the focus to the
    /// Loader, and the next series opened found it « still on something shown », left it, and
    /// answered no key at all — the bar included — whichever series it was.
    function settleFocus() {
        if (window.whoReadsOpen || linkScreen.active
                || Navigation.destination === Navigation.Reader)
            return
        const held = window.activeFocusItem
        if (held && held !== page && held !== navigationStart && !window.isAHolder(held)
                && held.visible)
            return
        const byKeys = !appNavigationCursor.pointerTookOver
        appNavigationCursor.clear()
        if (!byKeys) {
            navigationStart.forceActiveFocus(Qt.OtherFocusReason)
            return
        }
        if (Navigation.destination === Navigation.Shelf && shelf.comeBack())
            return
        if (Navigation.destination === Navigation.Series && window.seriesKeysOn.length > 0) {
            const left = window.namedWithin(seriesHolder.item, window.seriesKeysOn)
            if (left && left.keyStop === true) {
                appNavigationCursor.beginKeyboard(true)
                left.forceActiveFocus(Qt.TabFocusReason)
                return
            }
        }
        moveIntoScreen(true)
    }

    function continueNavigation(origin, forward) {
        appNavigationCursor.beginKeyboard(forward)
        const next = origin.nextItemInFocusChain(forward)
        if (next && next !== origin && next !== page) {
            next.forceActiveFocus(forward ? Qt.TabFocusReason : Qt.BacktabFocusReason)
            return true
        }

        appNavigationCursor.clear()
        return false
    }

    width: 1100
    height: 760
    // The smallest window there is (23/10/2026): at 800 × 560 every screen still has
    // somewhere to put what it shows; under it the series page showed no volume at all. The
    // numbers live in Widths, which the tests read too.
    minimumWidth: Widths.minimumWindowWidth
    minimumHeight: Widths.minimumWindowHeight
    visible: true
    title: qsTr("Leaf")

    color: Theme.paper

    onActiveChanged: {
        if (!active) {
            clearNavigation()
            return
        }
        // Back in front: another device may have read meanwhile, and the band asks again.
        Resume.reload()
        if (Navigation.destination === Navigation.Series && Series.identifier.length > 0)
            Entries.refreshProgress()
        // The question held on the wire may have outlived a sleeping machine.
        Changes.again()
    }

    // The server says when something moved (`Changes`), so nothing is asked on a timer while it
    // does. Against one that does not — an older server, a connection that dropped — the band
    // goes back to being asked again every half minute, while the window is in front and not on
    // the book itself.
    Binding {
        target: Resume
        property: "watching"
        value: window.active && Navigation.destination !== Navigation.Reader && !Changes.live
    }

    // Asked once there is a library to ask about, and for as long as there is one.
    Binding {
        target: Changes
        property: "listening"
        value: window.linked
    }

    // The list of libraries is told too, so the half-minute question that learned of a lock
    // has nothing left to learn.
    Binding {
        target: Libraries
        property: "told"
        value: Changes.live
    }

    // One pause for a burst, as for an import: a scan that files thirty volumes moves the
    // catalogue thirty times, and the server already says it once; this takes what is still on
    // its way. Nothing is asked of a screen nobody is looking at — `refreshAll` marks it out of
    // date and the way back asks.
    Timer {
        id: catalogueLanded

        interval: 400
        onTriggered: {
            window.refreshAll()
            Search.refresh()
        }
    }

    // This device's own reading comes back as a move of the same counter, a page at a time
    // while a book is open: coalesced, and not asked for at all while the book is.
    Timer {
        id: progressLanded

        interval: 400
        onTriggered: {
            Profiles.reading()
            window.refreshTheShelf()
            window.refreshTheCounts()
            if (window.reading) {
                // The book is open: what it records is drawn when it closes.
                window.readingMoved = true
                return
            }
            Resume.reload()
            if (Series.identifier.length === 0)
                return
            if (Navigation.destination === Navigation.Series) {
                Series.reload()
                Entries.refreshProgress()
            } else {
                window.seriesIsStale = true
            }
        }
    }

    Connections {
        target: Updates

        function onFound(version) {
            Warnings.updateFound(version)
        }
    }

    Connections {
        target: Health

        function onServerBehind(server) {
            Warnings.serverBehind(server)
        }
    }

    Connections {
        target: Changes

        function onCatalogueMoved() {
            catalogueLanded.restart()
        }

        function onProgressMoved() {
            progressLanded.restart()
        }

        function onProfilesMoved() {
            Profiles.ask()
            // What a profile keeps of its reading — the backdrop, the way a page changes — is
            // written by every device that reads with it, and is a move of this same counter:
            // asked again here, or the other device's choice waited for a change of profile.
            Profiles.reading()
        }

        function onLibrariesMoved() {
            Libraries.refresh()
        }

        // A scan another device began is on this screen's counter too; it asks its own state
        // every three seconds while one runs, and `Scan.finished` does the rest.
        function onScanMoved() {
            Scan.ask()
        }
    }
    /// The name of what last held the keys, and on which page: a row rebuilt by its model
    /// drops the focus to the page with the row it destroyed, and the same row comes back
    /// under the same name a moment later. Ticking a right, choosing how a device opens,
    /// closing the window a pencil opened — each rebuilt its list and left the keys on
    /// nothing, and the next Tab began again at the bar (audit, 25/10/2026).
    property string keysLastOn: ""
    property int keysLastWhere: -1

    function findTheKeysAgain(name, where) {
        const held = window.activeFocusItem
        if (held && held !== page && !window.isAHolder(held) && held !== window.contentItem)
            return
        if (where !== Navigation.destination || window.whoReadsOpen)
            return
        const again = window.namedWithin(window.showing, name)
        if (again)
            again.forceActiveFocus(Qt.OtherFocusReason)
    }

    function namedWithin(item, name) {
        if (!item || !item.visible || !item.enabled)
            return null
        if (item.objectName === name)
            return item
        for (let i = 0; i < item.children.length; ++i) {
            const found = window.namedWithin(item.children[i], name)
            if (found)
                return found
        }
        return null
    }

    onActiveFocusItemChanged: {
        const held = activeFocusItem
        // The page's own items only: a window over it gives the keys back to its opener when
        // it closes, and its buttons are no place to find them again.
        if (held && held !== page && held !== navigationStart && held.objectName.length > 0
                && window.belongsTo(page, held)) {
            window.keysLastOn = held.objectName
            window.keysLastWhere = Navigation.destination
            if (seriesHolder.item && window.belongsTo(seriesHolder.item, held)
                    && held.keyStop === true)
                window.seriesKeysOn = held.objectName
        } else if ((!held || held === page || window.isAHolder(held)
                    || held === window.contentItem)
                   && window.keysLastOn.length > 0) {
            Qt.callLater(window.findTheKeysAgain, window.keysLastOn, window.keysLastWhere)
        }
        appNavigationCursor.noteFocus(activeFocusItem)
        const owner = appNavigationCursor.region
        if (owner && activeFocusItem && !belongsTo(owner, activeFocusItem))
            clearNavigation()
    }

    // The three widths are declared once, in Widths, and fed from here — the one place that
    // knows how wide the window is, and how high.
    onWidthChanged: Widths.window = window.width
    onHeightChanged: Widths.height = window.height
    Component.onCompleted: {
        const kept = Preferences.windowFrame()
        if (kept.width !== undefined) {
            window.width = Math.max(window.minimumWidth, kept.width)
            window.height = Math.max(window.minimumHeight, kept.height)
            if (kept.maximized)
                window.visibility = Window.Maximized
        }
        Widths.window = window.width
        Widths.height = window.height
        if (window.linked) {
            Profiles.ask()
            Libraries.refresh()
        }
    }

    // Escape comes back. It is here rather than on each screen so that a screen written later
    // cannot forget it.
    Shortcut {
        // StandardKey is a global QML enumeration: there is deliberately no object to qualify.
        // qmllint disable unqualified
        // `sequences` and not `sequence`: a standard key may be bound to several, and the
        // singular form keeps only one of them — Qt says so on the console at every start.
        sequences: [StandardKey.Cancel]
        // qmllint enable unqualified
        onActivated: {
            // « Qui lit ? » first, when there is somewhere to go back to — and nothing at all
            // when there is not: Escape must not be the way out of a restricted profile.
            if (window.whoReadsOpen) {
                if (whoReads.closable)
                    window.whoReadsOpen = false
                return
            }
            // A selection is the topmost thing there is to take back.
            if (Selection.active) {
                Selection.clear()
                return
            }
            // The reader takes away one layer at a time — the full screen before the book —
            // and is the one screen that knows which layers it has up.
            const reader = screen.item as ReaderView
            if (Navigation.destination === Navigation.Reader && reader) {
                reader.peelOneLayer()
                return
            }
            // On the shelf Escape first clears the transient question. Only an already-empty
            // field means "leave this destination". On the shelf only: a series opened from
            // the results still has the question behind it, and Escape there emptied the
            // search nobody could see instead of going back to it.
            if (Navigation.destination === Navigation.Shelf && Shelf.query.length > 0)
                Shelf.searchFor("")
            // The same on a series page, for the volumes narrowed by its own field.
            else if (Navigation.destination === Navigation.Series && Entries.query.length > 0)
                Entries.searchFor("")
            else
                Navigation.back()
        }
    }

    // Focus is a page-wide concern. The cursor deliberately lives beside the Loader rather
    // than inside ShelfView: the toolbar, filters and later screens will join this same chain
    // without each inventing a private notion of keyboard versus pointer emphasis.
    NavigationCursor {
        id: appNavigationCursor

        objectName: "navigation-cursor"
    }

    FocusScope {
        id: page

        objectName: "page-navigation-root"
        anchors.fill: parent
        focus: true
        Keys.priority: Keys.BeforeItem

        function isArrow(key) {
            return key === Qt.Key_Left || key === Qt.Key_Right
                    || key === Qt.Key_Up || key === Qt.Key_Down
        }

        function isTab(key) {
            return key === Qt.Key_Tab || key === Qt.Key_Backtab
        }

        function goesForward(key, modifiers) {
            if (key === Qt.Key_Left || key === Qt.Key_Up || key === Qt.Key_Backtab)
                return false
            if (key === Qt.Key_Tab)
                return !(modifiers & Qt.ShiftModifier)
            return true
        }

        function beginNavigation(forward) {
            const origin = window.activeFocusItem
            if (!origin || origin === page || origin === navigationStart
                    || window.isAHolder(origin)) {
                // From nothing, the page starts where the eye starts: the bar. Direction does
                // not matter here — after a click on bare paper every key restarts there, and
                // the order runs bar, band, row, covers, and round again from either end.
                appNavigationCursor.beginKeyboard(true)
                return appBar.takeFocus(true)
            }
            return window.continueNavigation(origin, forward)
        }

        Keys.onPressed: event => {
            // The Menu key, or Shift+F10, that nothing focused answered: on a series page it
            // is the series' menu, wherever the focus stands — the bar included.
            if (event.key === Qt.Key_Menu
                    || (event.key === Qt.Key_F10 && (event.modifiers & Qt.ShiftModifier))) {
                const view = window.showing
                if (!linkScreen.active && !whoReads.visible && view && view.showCommands) {
                    view.showCommands()
                    event.accepted = true
                }
                return
            }
            if (!isArrow(event.key) && !isTab(event.key))
                return
            // The linking screen is a plain form: Qt's own Tab order through its two fields
            // and its button, and none of the shelf's order behind it. The reader's arrows
            // turn pages; taken here first, they walked a bar that is not on screen.
            if (linkScreen.active || whoReads.visible || Navigation.destination === Navigation.Reader)
                return

            // Left and Right edit the field. They join global navigation everywhere else,
            // including Up and Down from that same field.
            // The caret of a field that is typed in: Left and Right are its own. Only the
            // search field was spared, and the volume search and the rename field of the
            // settings lost the caret to the walk of the page.
            if (window.activeFocusItem
                    && window.activeFocusItem.visible
                    && (window.activeFocusItem.objectName === "search-field"
                        || window.activeFocusItem.cursorPosition !== undefined)
                    && (event.key === Qt.Key_Left || event.key === Qt.Key_Right))
                return

            // A composite region owns movement inside itself. BeforeItem is important here:
            // it also records Backtab's direction before Qt performs native focus traversal.
            // A pointer cursor is an anchor even while another item still owns active focus.
            // Keys follow the focus, and only the focus. A pointer resting somewhere used to
            // claim them too, which is how an arrow pressed while typing went to whatever the
            // mouse happened to be over instead of to the field it was typed in.
            if (appNavigationCursor.region
                    && window.belongsTo(appNavigationCursor.region,
                                        window.activeFocusItem)) {
                appNavigationCursor.requestNavigationKey(event.key, event.modifiers)
                event.accepted = true
                return
            }
            event.accepted = beginNavigation(goesForward(event.key, event.modifiers))
        }

        // A FocusScope remembers its last focused child. This neutral child prevents a click
        // on bare paper from silently restoring the grid that was meant to be forgotten.
        Item {
            id: navigationStart

            objectName: "navigation-start"
            width: 0
            height: 0
        }

        AppBar {
            id: appBar

            // The reader at rest is the page and nothing else; its own bar comes when called.
            visible: Navigation.destination !== Navigation.Reader
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            // Nothing under « Qui lit ? » takes a key or a click: Tab walked into the hidden
            // field, and Enter opened a series behind the screen.
            enabled: !window.whoReadsOpen
            // The highlight goes, the focus stays. Returning the focus to the page here is
            // what emptied the field of its focus when a pointer merely crossed a button.
            onPointerLeftTheShelf: window.clearNavigation()
            // Out of the bar and into the screen below — or round the other way, the screen
            // being the only other thing on the page. This is the whole of the order the eye
            // reads: bar, band, chips, covers, and back to the bar.
            onWentPast: forward => window.leaveBar(forward)
            onSettingsRequested: Navigation.open(Navigation.Settings)
            onImportRequested: importDialog.show()
            onWhoReadsRequested: window.askWhoReads()
            onPersonalRequested: window.togglePersonal()
        }

        // Built once and hidden, never destroyed. Inside the Loader it was torn down on the
        // way to the settings and rebuilt on the way back: the scroll went to the top, every
        // cover was decoded again and the skeleton flashed over a page the reader had already
        // read. The shelf is the one screen you always come back to, so it is the one screen
        // that stays.
        ShelfView {
            id: shelf

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: appBar.bottom
            anchors.bottom: parent.bottom
            visible: Navigation.destination === Navigation.Shelf
            enabled: !window.whoReadsOpen
            navigationCursor: window.navigationCursor
            onNavigationBoundary: (origin, forward) => window.leaveScreen(forward)
            onPointerNavigationCancelled: window.returnFocusToPage()
            onImportRequested: importDialog.show()
        }

        Loader {
            id: screen

            anchors.left: parent.left
            anchors.right: parent.right
            // The whole window for the reader: a hidden bar still has its height.
            anchors.top: appBar.visible ? appBar.bottom : parent.top
            anchors.bottom: parent.bottom
            enabled: !window.whoReadsOpen
            // Every destination that is not the shelf, drawn over it. It was pinned to the
            // shelf, which is why the settings button had to be left unwired: opening a
            // destination nothing draws changed the stack, showed the same page, and spent
            // the next Escape popping something nobody had seen.
            sourceComponent: {
                switch (Navigation.destination) {
                case Navigation.Settings:
                    return settingsScreen
                case Navigation.Reader:
                    return readerScreen
                default:
                    return null
                }
            }
        }

        // The series page, kept alive for as long as a series is in the stack: under the
        // settings or the reader it is hidden and not destroyed, as the shelf is. Drawn again
        // from nothing on every return, its covers were fetched again and came in one by one,
        // its rows were built again, and it stood at the top of the first tab wherever it had
        // been left.
        Loader {
            id: seriesHolder

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: appBar.visible ? appBar.bottom : parent.top
            anchors.bottom: parent.bottom
            enabled: !window.whoReadsOpen
            active: Navigation.holdsSeries
            visible: Navigation.destination === Navigation.Series
            sourceComponent: seriesScreen
        }

        // The common library, sealed and closed or being opened: a page in the place of whatever
        // would have read it, the bar above it untouched. Not over the settings, which need no
        // index and are where a device is unlinked.
        SealedPage {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: appBar.bottom
            anchors.bottom: parent.bottom
            z: 5
            visible: (Libraries.commonState !== "open" && !Libraries.inPersonal
                      || Libraries.inPersonal && Libraries.personalState === "opening")
                     && Navigation.destination !== Navigation.Settings && !linkScreen.active
            enabled: !window.whoReadsOpen
        }

        // Over the shelf and the bar, under the linking screen and every window: the code and
        // the profile windows open from here and stand in front of it.
        WhoReads {
            id: whoReads

            anchors.fill: parent
            z: 95
            visible: window.whoReadsOpen && !linkScreen.active
            onDismissed: window.whoReadsOpen = false
            onCodeNeeded: (target, mode) => window.askForCode(target, mode)
            onProfileDialogAsked: (mode, profile) => window.openProfileDialog(mode, profile)
            onManageAsked: window.openProfileSettings()
        }

        // Not linked to anything: the linking screen, over the whole window, bar included —
        // none of the shelf's commands mean anything without a library. A Loader and not a
        // hidden item, so that it is built when it opens: that is the moment it reads the
        // clipboard, and the moment it goes away for good once `Settings` holds a key.
        //
        // Only once the settings have loaded: the key arrives from the keyring a moment after
        // the window, and a linked client would otherwise flash this screen at every start.
        Loader {
            id: linkScreen

            anchors.fill: parent
            // Over the bar, which lifts itself above the shelf for its own menus.
            z: 100
            active: Settings.loaded && !Settings.configured
            sourceComponent: LinkView {
                focus: true
            }
            onLoaded: item.forceActiveFocus()
        }
    }

    // Dropped anywhere in the window, not only on the dialog. Letting a volume go over the
    // shelf and having nothing happen is the kind of silence a reader reads as "it does not
    // work here", and the answer is one line: open the dialog with it inside.
    DropArea {
        objectName: "window-drop"
        anchors.fill: parent
        // A volume dropped before there is a library has nowhere to go, and one dropped by a
        // profile that may not import would only meet the server's refusal.
        enabled: !linkScreen.active && Profiles.canImport
        onDropped: drop => {
            // The window's own drop zone is the one that takes a drop while the dialog is
            // open; here the dialog is shut, and what it was aimed at last is stale.
            if (!importDialog.opened)
                importDialog.aimAtNothing()
            if (ImportOffers.offerUrls(drop.urls) > 0) {
                importDialog.phase = importDialog.proposing
                importDialog.open()
            }
        }
    }

    // Over the page and under the bubbles: what a command answered stays readable on it.
    SelectionBar { }

    // And the card of an export on its way, which takes no room either.
    ExportBar { }

    ExportDialog { }

    Connections {
        target: Exports

        function onFinished(where, missing) {
            Warnings.exported(Exports.name, where, missing)
        }

        function onFailed(why) {
            Warnings.exportFailed(why)
        }
    }

    Connections {
        target: Navigation

        // The page is pointed at what navigation asked for, and the list follows once the page
        // knows its gaps: a hole belongs to the series and not to its files, so it travels from
        // one model to the other rather than being asked for twice.
        //
        // Here rather than inside `SeriesView`, because a screen that fetches on creation would
        // fetch again every time the Loader rebuilt it — and the whole arrangement of this page
        // is that nothing is thrown away to be asked for a second time.
        function onChanged() {
            // A selection is of what is drawn: it does not follow the reader to another page.
            Selection.clear()
            // After the Loader has built the page the keys are to go into.
            Qt.callLater(window.settleFocus)
            // Out of the reader: what the delay was holding is written now. If that sent a
            // write, what reading moved is asked for when the server has kept it — see
            // `onRecorded` below; asked now, the answer could still carry the page before.
            // Otherwise what was recorded while reading is asked for now, once.
            if (window.reading && Navigation.destination !== Navigation.Reader) {
                window.reading = false
                const sent = Reader.close()
                if (!sent && window.readingMoved)
                    window.showWhatReadingMoved(Reader.seriesId)
                window.readingMoved = false
            }
            // Into it: the window first, because the pages are asked at one page's width, and
            // the series page left as it was, so that coming back is not opening it again.
            if (Navigation.destination === Navigation.Reader) {
                window.reading = true
                Reader.relayout(Qt.size(window.width, window.height))
                Reader.open(Navigation.parameters.series ?? "", Navigation.parameters.entry ?? "")
                return
            }
            // Back on the wall, once, with whatever changed under it while it was hidden.
            if (Navigation.destination === Navigation.Shelf && window.shelfIsStale) {
                Shelf.refresh()
                window.shelfIsStale = false
            }
            if (Navigation.destination === Navigation.Shelf && window.countsAreStale) {
                Filters.refresh()
                window.countsAreStale = false
            }
            // Off the page, onto the shelf: what it was holding is let go. Kept, the next series
            // opened on the last one's cover and title for as long as its answer took — and a
            // shelf seen in between did not make that any less wrong. Under the settings it is
            // kept, as under the reader: the series is still below in the stack, and asked for
            // again, every request of its page was made twice for nothing and drawn in seven
            // stages when one came back.
            if (Navigation.destination === Navigation.Shelf) {
                Series.forget()
                Entries.forget()
                Elsewhere.forget()
                window.seriesIsStale = false
                window.seriesKeysOn = ""
                return
            }
            if (Navigation.destination !== Navigation.Series)
                return
            const asked = Navigation.parameters.series ?? ""
            if (asked.length > 0 && asked !== Series.identifier) {
                Series.point(asked)
                // Another series on a page kept alive: at the top of its first tab.
                window.seriesKeysOn = ""
                if (seriesHolder.item)
                    seriesHolder.item.startOver()
            } else if (window.seriesIsStale) {
                window.seriesIsStale = false
                Series.reload()
                Entries.reload()
            }
        }
    }

    // Over everything and taking no room from it: a bubble is a layer, and the screen under
    // it must not move when one appears.
    // Its action and its cross are reached by the keys too: a bubble offering « Réessayer »
    // could only be answered with the pointer. After the screen and before the bar, which is
    // where a bubble stands to the eye — over the page, apart from it.
    ToastStack {
        id: toasts

        Keys.onPressed: event => event.accepted = toastWalk.step(event)
    }

    KeyWalk {
        id: toastWalk

        region: toasts
        onWentPast: forward => {
            appNavigationCursor.beginKeyboard(forward)
            if (forward)
                appBar.takeFocus(true)
            else
                window.moveIntoScreen(false)
        }
    }

    // What warns, connected to what happens. Every sentence is written in C++ — a `.qml` that
    // composed one would be a `.qml` writing French, and the next one would write it
    // differently.
    Connections {
        target: Imports

        function onSettled(went, subject, said) {
            Warnings.importSettled(went, subject, said)
            // What landed is on the wall without anybody pressing « Voir ». It was not: the
            // shelf was asked again only from the bubble's button.
            if (went)
                importsLanded.restart()
        }
    }

    // One refresh for a batch: every file of thirty landing asked for the shelf, the pills, the
    // band and the open page again, thirty times in a row. A pause long enough to take the
    // next one that is already on its way, short enough to be the moment it lands.
    Timer {
        id: importsLanded

        interval: 400
        // Not while the import window is open: the wall is behind it, and what arrived would
        // come in where nobody can see it. It comes in when the window is shut.
        onTriggered: window.refreshAll(true)
    }

    Connections {
        target: importDialog

        function onClosed() {
            if (!window.arrivalsWaiting)
                return
            window.arrivalsWaiting = false
            window.refreshAll(true)
        }
    }

    Connections {
        target: Scan

        function onFinished() {
            if (Scan.trouble.length > 0)
                Warnings.scanFailed(Scan.trouble)
            else
                Warnings.scanFinished(Scan.counts)
            // What the scan found is on the wall and in its counts without a restart. It
            // was neither: a scan changed the library and nothing on screen asked again. A
            // scan names no series, so this is the one change that asks for all of it.
            window.refreshAll()
            // « 41 séries » on the settings screen, if that is where the scan was watched
            // from. Asked for when the screen opens, and so only here when it is open.
            if (Navigation.destination === Navigation.Settings)
                Health.ask()
        }
    }

    Connections {
        target: Commands

        function onSaved(where) {
            Warnings.copySaved(where)
        }

        function onChanged() {
            if (Commands.trouble.length > 0)
                Warnings.commandRefused(Commands.trouble)
        }

        // What a command changed, brought back to what is showing it. The page does not guess —
        // a mark set from a menu is a fact on the server, and the screen asks again rather than
        // moving its own rows to match what it just sent — but it asks for what moved, and only
        // where somebody is looking. Asking for all of it turned one word into four answers and
        // a grid rebuilt from nothing, which is what a reader saw as the page reloading.
        // A series or a file rewritten: its tile, its page and its list are asked again, and
        // the list in full, since a number changed moves a volume to another place.
        function onEdited(seriesId, entryId) {
            Library.touched(seriesId)
            if (seriesId.length > 0 && seriesId === Series.identifier)
                Entries.reload()
            Resume.reload()
        }

        function onMarked(seriesId, entryId) {
            // The one series, once, for its tile, the header of its page, its place among
            // its editions and in its universe — and the counts move with its tile.
            Library.touched(seriesId)
            // Not `reload`: the list did not change. The same files, in the same order, with
            // one state different — so only the states are asked for again.
            if (seriesId.length > 0 && seriesId === Series.identifier)
                Entries.refreshProgress()
            // The band is on this page as much as on the shelf, and marking a volume moves
            // where one resumes.
            Resume.reload()
        }
    }

    // Linked: the shelf, the counts and the band were asked for before there was a library,
    // and answered that there was none. Asked again now that there is.
    Connections {
        target: Linking

        function onLinked() {
            window.refreshAll()
        }

        // A clicked link that found a library already linked: the settings, on the tab that holds
        // the library, which shows the sentence that says why nothing else happened.
        function onRefusedWhileLinked() {
            if (Navigation.destination !== Navigation.Settings)
                Navigation.open(Navigation.Settings)
            Qt.callLater(() => {
                if (screen.item && screen.item.section !== undefined)
                    screen.item.section = screen.item.library
            })
        }
    }

    // The library on screen wears its own palette; the commune keeps the application's green.
    Binding {
        target: Theme
        property: "palette"
        value: Libraries.accent
    }

    // An import out holds the library: it is not left or entered under a transfer.
    Binding {
        target: Libraries
        property: "held"
        value: ImportTally.inFlight > 0
    }

    Shortcut {
        sequence: "Ctrl+Shift+L"
        context: Qt.WindowShortcut
        enabled: Libraries.available && !window.whoReadsOpen
        onActivated: window.togglePersonal()
    }

    PersonalDialog {
        id: personalDialog

        onKeyKeptAfterCreation: Warnings.personalCreated()
    }

    LeaveDialog {
        id: leaveDialog

        onConfirmed: {
            Libraries.leave()
            window.whoReadsOpen = true
        }
    }

    // Unlinked, here or on the server: the link screen covers everything, and once a library
    // is linked again the shelf is what is under it — not the settings the person left from.
    // Moved: everything on screen was asked of the old address.
    Connections {
        target: Bond

        function onUnlinked() {
            while (Navigation.canGoBack)
                Navigation.back()
        }

        function onMoved() {
            window.refreshAll()
            // Another server, other profiles.
            Profiles.ask()
            Changes.restart()
        }
    }

    // What a bubble offered, done. The bubble knows what was said and not what to do about
    // it, which is why it asks here.
    Connections {
        target: Toasts

        function onActed(what, subject) {
            // The shelf, refreshed: what just landed is on it, and there is no series
            // identifier to open — an import knows the folder it was given and not what the
            // scan made of it.
            if (what === Toasts.See) {
                // Coming onto the shelf from another page asks for it when it was out of date;
                // asked again here that was two requests for one wall. On the shelf already
                // opening does nothing, so there the one asked here is the only one.
                const askedOnTheWay = window.shelfIsStale
                Navigation.open(Navigation.Shelf, {})
                if (!askedOnTheWay)
                    window.refreshTheShelf()
            }
            else if (what === Toasts.Retry)
                importDialog.show()
            else if (what === Toasts.OpenFolder)
                Commands.showTheFolder(subject)
            else if (what === Toasts.Reopen)
                personalDialog.ask("unlock")
        }
    }

    // The one confirmation that stands in front of something a scan will not undo. Here
    // rather than on the page: the same modal opens from a shelf tile, and the shelf is not
    // the page.
    EraseDialog { }

    CodeDialog {
        id: codeDialog

        onCodeTyped: code => window.openProfileDialog("new", null, code)
    }

    ProfileDialog {
        id: profileDialog
    }

    // Over everything else it can be asked from: a code made in the profile window and one
    // recovered in the code window both end here, and neither is still open to show it.
    RecoveryDialog { }

    ProfileRemoval {
        id: profileRemoval
    }

    ImportDialog {
        id: importDialog
    }

    // The chapter a volume's menu asked to replace is known once the server has listed them.
    Connections {
        target: ImportOffers

        function onChapterAimed(id, name) {
            importDialog.showFor("CHAPTER", id, name)
        }

        // Asked by a tile's menu, on the shelf or in a search, where the window's dialog is out
        // of reach: « Réimporter… » there said nothing and opened nothing.
        function onReimportWanted(kind, id, name, volumes) {
            importDialog.showFor(kind, id, name, volumes)
        }
    }

    Component {
        id: settingsScreen

        SettingsView {
            onProfileDialogAsked: (mode, profile) => window.openProfileDialog(mode, profile)
            onProfileRemovalAsked: profile => window.removeProfile(profile)
            onPersonalAsked: face => personalDialog.ask(face)
        }
    }

    Component {
        id: readerScreen

        ReaderView { }
    }

    Component {
        id: seriesScreen

        SeriesView {
            // The import belongs to the window, not to a row: a dialog opened from inside a
            // list would go with the list the moment its model answers again.
            onReimportAsked: (kind, id, name, volumes) => importDialog.showFor(kind, id, name, volumes)
            onChapterAsked: (entryId, name) => ImportOffers.aimAtChapterOf(entryId, name)
            onNavigationBoundary: forward => window.leaveScreen(forward)
        }
    }

    Connections {
        target: Profiles

        function onSwitched() {
            // Another profile has a library of its own, or none: asked again, and the padlock
            // follows. The server closed the personal one with the change.
            Libraries.refresh()
            window.readAsAnotherProfile()
        }
    }

    Connections {
        target: Series

        function onChanged() {
            // The answer for the series pointed at: pointed at another, the old one is kept under
            // the eye and its gaps and arcs are the old series'.
            if (!Series.settled)
                return
            // The same series, said again: a volume deleted or found moved its gaps and its
            // arcs, which the list was woven with when it was pointed.
            if (Series.identifier === Entries.pointedAt) {
                Entries.follow(Series.missingVolumes, Series.arcCount)
                return
            }
            Entries.point(Series.identifier, Series.missingVolumes, Series.arcCount)
            // The universe block follows the same page. Pointed even at a series that belongs
            // to no universe, because that is how it learns to draw nothing: a block still
            // holding the last universe would offer the wrong places to go.
            Elsewhere.point(Series.universeId, Series.universe, Series.identifier)
        }
    }

    // A position the server kept. Asked for now when nobody is reading, and on leaving
    // otherwise: two answers per page turned, for screens hidden under the book, would be
    // requests nobody looks at.
    Connections {
        target: Reader

        function onRecorded(seriesId) {
            if (window.closingAfterWrite) {
                window.close()
                return
            }
            if (window.reading)
                window.readingMoved = true
            else
                window.showWhatReadingMoved(seriesId)
        }

        // Refused is answered too: the close waited for an answer, not for a success.
        function onRefused() {
            if (window.closingAfterWrite)
                window.close()
        }
    }

    // A series changed in a way only a fresh page can place: marked read under « Non lues »
    // it simply left, but under « Terminées » it has to come in somewhere, and ordered by
    // reading it moves. Asked where the wall is seen, and on the way back otherwise.
    Connections {
        target: Shelf

        function onOutOfOrder() {
            window.refreshTheShelf()
        }
    }

    // Gone from the disk. A page showing an edition that no longer exists goes back to the
    // shelf rather than staying on a header nothing can answer for.
    Connections {
        target: Erasure

        function onErased(seriesId, entryId) {
            // The tile, or the rows of the file, leave where they stand; a series losing one
            // file is asked for once, for its « 6 tomes ».
            Library.erased(seriesId, entryId)
            // Every axis of what left loses one — its genres, its authors, its medium — and
            // only the server has them all.
            window.refreshTheCounts()
            Resume.reload()
            if (entryId.length > 0) {
                // The list lost a row and the page's counts are in `Library`'s answer.
                if (seriesId === Series.identifier)
                    Entries.reload()
                return
            }
            if (Navigation.destination === Navigation.Series
                    && seriesId === Series.identifier)
                Navigation.back()
        }
    }

    // Where the reader stands, handed to the block that writes « ici »: a reading order may
    // send the same work round twice, and only the list of volumes knows which stretch is the
    // one being read. Bound here rather than read by the block, which would then have to know
    // about a model it has nothing else to do with.
    Connections {
        target: Entries

        function onChanged() {
            if (Series.identifier === Elsewhere.pointedAt)
                Elsewhere.readAt(Entries.reading)
        }
    }
}
