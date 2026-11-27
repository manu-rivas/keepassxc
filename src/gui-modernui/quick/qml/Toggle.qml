// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickBridge for the contract.

import QtQuick
import QtQuick.Controls.Basic

// Small switch drawn from the theme tokens
AbstractButton {
    id: toggle
    property var pal: theme.details
    checkable: true
    implicitWidth: 38
    implicitHeight: 22
    focusPolicy: Qt.StrongFocus
    Accessible.role: Accessible.CheckBox
    Accessible.name: text

    background: Rectangle {
        radius: height / 2
        color: toggle.checked ? toggle.pal.accent : toggle.pal.borderStrong
        border.width: toggle.visualFocus ? 2 : 0
        border.color: toggle.pal.focusRing
        Behavior on color { ColorAnimation { duration: 120 } }
        Rectangle {
            width: parent.height - 4
            height: width
            radius: width / 2
            y: 2
            x: toggle.checked ? parent.width - width - 2 : 2
            color: "white"
            Behavior on x { NumberAnimation { duration: 140; easing.type: Easing.OutCubic } }
        }
    }
    contentItem: Item {}
}
