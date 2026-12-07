pragma Singleton

// What a key press on a button means, said once.
//
// « Espace, Entrée, Retour » was copied by hand into fifty-odd handlers; a copy that forgot
// one of the three made a control that answered two keys out of three, and nothing failed.
// The auto-repeat of a held key is not decided here: callers that must not repeat read
// `event.isAutoRepeat` beside it, as `ActionButton` does.

import QtQuick

QtObject {
    /// Whether the key event asks to activate what has the focus.
    function activates(event) {
        return event.key === Qt.Key_Space || event.key === Qt.Key_Return
               || event.key === Qt.Key_Enter
    }
}
