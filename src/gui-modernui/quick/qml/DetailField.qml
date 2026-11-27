// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickBridge for the contract.

import QtQuick
import QtQuick.Layouts

// One field of the details card: caption above the value, trailing action buttons
Item {
    id: field
    property string label
    property var pal: theme.details
    property bool divider: true
    default property alias content: valueSlot.data
    property alias actions: actionRow.data

    Layout.fillWidth: true
    implicitHeight: column.implicitHeight + 20

    Column {
        id: column
        anchors.left: parent.left
        anchors.right: actionRow.left
        anchors.leftMargin: 16
        anchors.rightMargin: 8
        anchors.verticalCenter: parent.verticalCenter
        spacing: 3
        Text {
            text: field.label
            font: theme.captionFont
            color: field.pal.textSecondary
        }
        Item {
            id: valueSlot
            width: parent.width
            implicitHeight: childrenRect.height
            height: implicitHeight
        }
    }
    Row {
        id: actionRow
        anchors.right: parent.right
        anchors.rightMargin: 10
        anchors.verticalCenter: parent.verticalCenter
        spacing: 2
    }
    Rectangle {
        visible: field.divider
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: 16
        height: 1
        color: field.pal.border
    }
}
