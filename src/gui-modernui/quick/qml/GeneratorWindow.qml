// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only.

import QtQuick
import QtQuick.Controls.Basic

// Standalone password generator window: the generator without a target input (copy only)
Rectangle {
    id: window
    color: theme.details.surface
    PasswordGenerator {
        id: generatorPopup
        generator: generatorSession
        pal: theme.details
        modal: false
        closePolicy: Popup.CloseOnEscape
        x: 0
        y: 0
        width: window.width
        onImplicitHeightChanged: dialog.fitHeight(Math.ceil(implicitHeight))
        background: Rectangle { color: theme.details.surface }
        onClosed: dialog.close()
    }
    Component.onCompleted: { generatorPopup.open(); dialog.fitHeight(Math.ceil(generatorPopup.implicitHeight)) }
}
