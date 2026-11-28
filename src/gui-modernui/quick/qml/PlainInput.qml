// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickBridge for the contract.

import QtQuick
import QtQuick.Controls.Basic

// Borderless text input used inside editor cards
TextField {
    id: input
    property var pal: theme.details
    property bool secret: false
    property bool revealed: false

    padding: 0
    leftPadding: 0
    rightPadding: 0
    topPadding: 2
    bottomPadding: 2
    selectByMouse: true
    font: secret && !revealed ? theme.bodyFont : (secret ? theme.monoFont : theme.bodyFont)
    color: pal.cardText
    placeholderTextColor: pal.textTertiary
    selectionColor: Qt.rgba(pal.accent.r, pal.accent.g, pal.accent.b, 0.35)
    selectedTextColor: pal.cardText
    echoMode: secret && !revealed ? TextInput.Password : TextInput.Normal
    // Secrets: no predictive text or input-method learning
    inputMethodHints: secret ? (Qt.ImhSensitiveData | Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase)
                             : Qt.ImhNone
    background: null
    // The cursor shows whenever the input has focus (see InputCursor)
    cursorDelegate: Item {}
    InputCursor { input: input }
    // Secrets: keystrokes are shielded from other processes while this input has focus (macOS Secure Event
    // Input), as PasswordWidget does in the Classic UI
    onActiveFocusChanged: if (secret) inputGuard.protect(input, activeFocus)
    onSecretChanged: inputGuard.protect(input, secret && activeFocus)
}
