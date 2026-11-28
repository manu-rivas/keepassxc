// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickBridge for the contract.

import QtQuick
import QtQuick.Controls.Basic

// Flat icon-only button; the accessible name doubles as the tooltip
AbstractButton {
    id: button
    property string iconName
    property var pal: theme.main
    property int iconSize: 16
    property bool subtle: false
    // A fixed icon color (a star that is on); null for the usual ones
    property var tint: null

    implicitWidth: 28
    implicitHeight: 28
    focusPolicy: Qt.TabFocus
    hoverEnabled: true
    Accessible.name: text
    Accessible.role: Accessible.Button
    display: AbstractButton.IconOnly

    // The text is often a name from the database ("Remove <attachment>"): plain text only, see PlainToolTip
    property bool tipEnabled: true
    Loader {
        anchors.fill: parent
        active: button.tipEnabled && button.hovered && button.text.length > 0
        sourceComponent: PlainToolTip {
            text: button.text
            visible: true
        }
    }

    background: Rectangle {
        radius: theme.radiusSm
        color: !button.enabled ? "transparent"
               : button.down ? button.pal.surfaceSelected : button.hovered ? button.pal.surfaceHover : "transparent"
        border.width: button.visualFocus ? 2 : 0
        border.color: button.pal.focusRing
    }
    contentItem: Item {
        ModernIcon {
            anchors.centerIn: parent
            name: button.iconName
            size: button.iconSize
            color: button.enabled && button.tint ? button.tint
                 : button.enabled ? (button.hovered ? button.pal.textPrimary : button.pal.textSecondary)
                                  : button.pal.textTertiary
        }
    }
}
