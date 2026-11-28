// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickBridge for the contract.

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Collapsible editor card: a header row (icon, title, one-line summary, chevron) and content shown when open
Rectangle {
    id: section
    property string iconName
    property string title
    property string summary
    property bool expanded: false
    property var pal: theme.details
    default property alias content: body.data

    Layout.fillWidth: true
    radius: theme.radiusLg + 2
    color: pal.surface
    border.width: 1
    border.color: pal.border
    implicitHeight: header.height + (expanded ? body.implicitHeight + 12 : 0)
    clip: true
    Behavior on implicitHeight { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }

    AbstractButton {
        id: header
        width: parent.width
        height: 56
        hoverEnabled: true
        focusPolicy: Qt.TabFocus
        text: section.title
        Accessible.name: section.title
        Accessible.role: Accessible.Button
        Accessible.description: section.expanded ? qsTr("Expanded") : qsTr("Collapsed")
        onClicked: section.expanded = !section.expanded
        background: Rectangle {
            radius: section.radius
            color: header.hovered ? section.pal.surfaceHover : "transparent"
            border.width: header.visualFocus ? 2 : 0
            border.color: section.pal.focusRing
        }
        contentItem: Item {
            ModernIcon {
                x: 16
                anchors.verticalCenter: parent.verticalCenter
                name: section.iconName
                size: 18
                color: section.expanded ? section.pal.accent : section.pal.textSecondary
            }
            Column {
                anchors.left: parent.left
                anchors.leftMargin: 48
                anchors.right: chevron.left
                anchors.rightMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                Text {
                    textFormat: Text.PlainText
                    width: parent.width
                    text: section.title
                    font: theme.bodyStrongFont
                    color: section.pal.cardText
                    elide: Text.ElideRight
                }
                Text {
                    textFormat: Text.PlainText
                    width: parent.width
                    visible: section.summary.length > 0
                    text: section.summary
                    font: theme.captionFont
                    color: section.pal.cardTextSecondary
                    elide: Text.ElideRight
                }
            }
            Text {
                textFormat: Text.PlainText
                id: chevron
                anchors.right: parent.right
                anchors.rightMargin: 18
                anchors.verticalCenter: parent.verticalCenter
                text: "›"
                font.pixelSize: 20
                color: section.pal.textTertiary
                rotation: section.expanded ? 90 : 0
                Behavior on rotation { NumberAnimation { duration: 140 } }
            }
        }
    }

    ColumnLayout {
        id: body
        anchors.top: header.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        spacing: 8
        visible: section.expanded
        opacity: section.expanded ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 120 } }
    }
}
