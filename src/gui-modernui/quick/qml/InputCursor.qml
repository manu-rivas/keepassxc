// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only.

import QtQuick

// Text cursor of an input, drawn from the input's focus alone. Qt's own cursor only appears once the input
// has been told it is focused by a focus event, which an input focused from code can miss until the first
// key press: an empty field then showed no cursor at all. Used as `InputCursor { input: control }` inside
// the control, together with `cursorDelegate: Item {}` to turn the built-in one off.
Rectangle {
    id: caret
    required property Item input
    readonly property bool wanted: input.activeFocus && input.enabled && !input.readOnly
                                   && input.selectionStart === input.selectionEnd
    property bool lit: true

    // Never inside the padding: the rectangle of an input that has not laid out any text yet can lag behind
    x: Math.round(Math.max(input.cursorRectangle.x, input.leftPadding))
    y: Math.max(input.cursorRectangle.y, input.topPadding)
    width: 1.5
    height: input.cursorRectangle.height
    color: input.color
    visible: wanted && lit

    Timer {
        id: blink
        // Qt.styleHints: there in every Qt 6 (Application.styleHints is newer)
        // 0: the system asks for a caret that does not blink
        readonly property int flashTime: Qt.styleHints ? Qt.styleHints.cursorFlashTime : 1000
        interval: flashTime > 0 ? flashTime / 2 : 1000
        running: caret.wanted && flashTime > 0
        repeat: true
        onTriggered: caret.lit = !caret.lit
        onRunningChanged: caret.lit = true
    }
    // Steady while typing or moving, as a native cursor
    Connections {
        target: caret.input
        function onCursorRectangleChanged() {
            caret.lit = true
            if (blink.running)
                blink.restart()
        }
    }
}
