// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickBridge for the contract.

import QtQuick
import QtQuick.Controls.Basic

// Sidebar navigation row: icon + label, rounded hover/selection
AbstractButton {
    id: item
    property string iconName
    property bool selected: false
    property var pal: theme.sidebar
    // Icon color when not selected (e.g. a tag's color); empty for the default
    property string iconColor: ""
    // Extra room before the icon
    property int indent: 0

    implicitHeight: theme.sidebarRowHeight
    focusPolicy: Qt.TabFocus
    hoverEnabled: true
    Accessible.name: text
    Accessible.role: Accessible.Button

    background: Rectangle {
        radius: theme.radiusMd
        color: item.selected ? item.pal.surfaceSelected : item.hovered ? item.pal.surfaceHover : "transparent"
        border.width: item.visualFocus ? 2 : 0
        border.color: item.pal.focusRing
    }
    contentItem: Row {
        leftPadding: 10 + item.indent
        spacing: 10
        ModernIcon {
            anchors.verticalCenter: parent.verticalCenter
            name: item.iconName
            size: 16
            color: item.iconColor.length > 0 ? item.iconColor : item.selected ? item.pal.accent : item.pal.textSecondary
        }
        Text {
            textFormat: Text.PlainText
            anchors.verticalCenter: parent.verticalCenter
            text: item.text
            font: item.selected ? theme.bodyStrongFont : theme.bodyFont
            color: item.pal.textPrimary
            elide: Text.ElideRight
            width: item.width - 46 - item.indent
        }
    }
}
