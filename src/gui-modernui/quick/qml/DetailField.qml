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
    // A row that can be clicked as a whole (the details pane copies the value): hover feedback and a hint
    property bool interactive: false
    property string hint: qsTr("Click to copy")
    signal activated()
    default property alias content: valueSlot.data
    property alias actions: actionRow.data

    Layout.fillWidth: true
    implicitHeight: column.implicitHeight + 20

    Rectangle {
        anchors.fill: parent
        anchors.margins: 3
        radius: theme.radiusMd
        color: field.pal.accent
        opacity: !field.interactive ? 0 : rowTap.pressed ? 0.12 : rowHover.hovered ? 0.06 : 0
        Behavior on opacity { NumberAnimation { duration: 110 } }
    }
    Item {
        // The value side of the row; the action buttons keep their own clicks
        anchors.left: parent.left
        anchors.right: actionRow.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        enabled: field.interactive
        HoverHandler { id: rowHover; cursorShape: Qt.PointingHandCursor }
        TapHandler { id: rowTap; onTapped: field.activated() }
    }

    Column {
        id: column
        anchors.left: parent.left
        anchors.right: actionRow.left
        anchors.leftMargin: 16
        anchors.rightMargin: 8
        anchors.verticalCenter: parent.verticalCenter
        spacing: 3
        Row {
            spacing: 6
            Text {
                textFormat: Text.PlainText
                text: field.label
                font: theme.captionFont
                color: field.pal.textSecondary
            }
            Text {
                textFormat: Text.PlainText
                visible: field.interactive
                text: field.hint
                font: theme.captionFont
                color: field.pal.accent
                opacity: rowHover.hovered ? 1 : 0
                Behavior on opacity { NumberAnimation { duration: 110 } }
            }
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
