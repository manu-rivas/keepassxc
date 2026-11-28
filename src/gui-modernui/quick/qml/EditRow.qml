// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickBridge for the contract.

import QtQuick
import QtQuick.Layouts

// One editable row of an editor card: leading icon, small label above a borderless input, trailing actions.
// The label turns to the accent color while the input has focus (1Password/Proton Pass style).
Item {
    id: row
    property string iconName
    property string label
    property alias input: field
    property alias placeholder: field.placeholderText
    property alias secret: field.secret
    property alias revealed: field.revealed
    property alias actions: actionRow.data
    property alias below: belowSlot.data
    property bool divider: true
    property var pal: theme.details
    signal edited()

    Layout.fillWidth: true
    implicitHeight: Math.max(60, column.implicitHeight + 22)

    Rectangle {
        anchors.fill: parent
        anchors.margins: 1
        radius: theme.radiusLg
        color: field.activeFocus ? Qt.rgba(row.pal.accent.r, row.pal.accent.g, row.pal.accent.b, row.pal.dark ? 0.08 : 0.05)
                                 : "transparent"
        Behavior on color { ColorAnimation { duration: 120 } }
    }

    ModernIcon {
        id: leading
        x: 16
        y: 21
        name: row.iconName
        size: 18
        color: field.activeFocus ? row.pal.accent : row.pal.textSecondary
    }
    Column {
        id: column
        anchors.left: parent.left
        anchors.leftMargin: row.iconName.length > 0 ? 48 : 16
        anchors.right: actionRow.left
        anchors.rightMargin: 8
        anchors.verticalCenter: parent.verticalCenter
        spacing: 2
        Text {
            textFormat: Text.PlainText
            text: row.label
            font: theme.captionFont
            color: field.activeFocus ? row.pal.accent : row.pal.textSecondary
        }
        PlainInput {
            id: field
            width: parent.width
            pal: row.pal
            Accessible.name: row.label
            onTextEdited: row.edited()
        }
        Item {
            id: belowSlot
            width: parent.width
            implicitHeight: childrenRect.height
            height: implicitHeight
            visible: children.length > 0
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
        visible: row.divider
        anchors.bottom: parent.bottom
        anchors.left: column.left
        anchors.right: parent.right
        height: 1
        color: row.pal.border
    }
}
