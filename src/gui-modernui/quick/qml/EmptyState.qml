// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickBridge for the contract.

import QtQuick
import QtQuick.Layouts

// Centered placeholder: tinted icon disc, title, message and an optional action
Item {
    id: empty
    property string iconName
    property string title
    property string message
    property string actionText
    property var pal: theme.main
    signal actionTriggered()

    ColumnLayout {
        anchors.centerIn: parent
        width: Math.min(parent.width - 48, 320)
        spacing: 8
        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            width: 76
            height: 76
            radius: 38
            color: Qt.rgba(empty.pal.accent.r, empty.pal.accent.g, empty.pal.accent.b, empty.pal.dark ? 0.18 : 0.10)
            ModernIcon {
                anchors.centerIn: parent
                name: empty.iconName
                size: 32
                color: empty.pal.accent
            }
        }
        Item { implicitHeight: 6 }
        Text {
            textFormat: Text.PlainText
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: empty.title
            font: theme.titleFont
            color: empty.pal.textPrimary
            wrapMode: Text.WordWrap
        }
        Text {
            textFormat: Text.PlainText
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: empty.message
            font: theme.bodyFont
            color: empty.pal.textSecondary
            wrapMode: Text.WordWrap
            visible: text.length > 0
        }
        TextButton {
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: 8
            visible: empty.actionText.length > 0
            text: empty.actionText
            primary: true
            pal: empty.pal
            onClicked: empty.actionTriggered()
        }
    }
}
