// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickBridge for the contract.

import QtQuick
import QtQuick.Controls.Basic

// Text button: "primary" is filled with the accent color, otherwise a quiet bordered button
AbstractButton {
    id: button
    property string iconName
    property bool primary: false
    property var pal: theme.main

    implicitHeight: 32
    implicitWidth: row.implicitWidth + 24
    focusPolicy: Qt.StrongFocus
    hoverEnabled: true
    Accessible.name: text
    Accessible.role: Accessible.Button

    background: Rectangle {
        radius: theme.radiusMd
        color: button.primary
               ? (button.down ? button.pal.accentPressed : button.hovered ? button.pal.accentHover : button.pal.accent)
               : (button.down ? button.pal.surfaceSelected : button.hovered ? button.pal.surfaceHover : button.pal.surface)
        border.width: button.visualFocus ? 2 : (button.primary ? 0 : 1)
        border.color: button.visualFocus ? button.pal.focusRing : button.pal.border
    }
    contentItem: Item {
        Row {
            id: row
            anchors.centerIn: parent
            spacing: 6
            ModernIcon {
                anchors.verticalCenter: parent.verticalCenter
                name: button.iconName
                size: 15
                color: label.color
            }
            Text {
                textFormat: Text.PlainText
                id: label
                anchors.verticalCenter: parent.verticalCenter
                text: button.text
                font: theme.bodyStrongFont
                color: button.primary ? button.pal.textOnAccent : button.pal.textPrimary
            }
        }
    }
}
