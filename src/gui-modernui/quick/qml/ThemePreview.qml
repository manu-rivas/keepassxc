// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickBridge for the contract.

import QtQuick
import QtQuick.Layouts

// Miniature of the main window drawn from the theme tokens, with synthetic sample entries only
Rectangle {
    id: preview
    objectName: "modernThemePreview"
    color: theme.main.sidebar

    readonly property var sample: [
        { title: "Email", user: "alex@example.com", hue: 0.58 },
        { title: "Demo Bank", user: "customer-0042", hue: 0.42 },
        { title: "Forum", user: "alex_d", hue: 0.62 },
        { title: "Photo Share", user: "alex.demo", hue: 0.70 }
    ]

    Text {
        textFormat: Text.PlainText
        x: 24
        y: 18
        text: qsTr("Preview")
        font: theme.sectionFont
        color: theme.main.textTertiary
    }

    Rectangle {
        id: frame
        anchors.fill: parent
        anchors.margins: 24
        anchors.topMargin: 44
        radius: theme.radiusLg + 2
        clip: true
        color: theme.main.content
        border.width: 1
        border.color: theme.main.borderStrong

        RowLayout {
            anchors.fill: parent
            anchors.margins: 1
            spacing: 0

            // Sidebar
            Rectangle {
                Layout.fillHeight: true
                Layout.preferredWidth: Math.max(130, frame.width * 0.24)
                color: theme.sidebar.background
                Column {
                    x: 10
                    y: 14
                    width: parent.width - 20
                    spacing: 3
                    Text { textFormat: Text.PlainText; text: "Demo Vault"; font: theme.bodyStrongFont; color: theme.sidebar.textPrimary; leftPadding: 6; bottomPadding: 8 }
                    Repeater {
                        model: [qsTr("All Entries"), "Work", "Social", "Finance"]
                        delegate: Rectangle {
                            required property string modelData
                            required property int index
                            width: parent.width
                            height: theme.sidebarRowHeight - 4
                            radius: theme.radiusMd
                            color: index === 0 ? theme.sidebar.surfaceSelected : "transparent"
                            Text {
                                textFormat: Text.PlainText
                                x: 10
                                anchors.verticalCenter: parent.verticalCenter
                                text: modelData
                                font: index === 0 ? theme.bodyStrongFont : theme.bodyFont
                                color: theme.sidebar.textPrimary
                            }
                        }
                    }
                }
            }
            Rectangle { Layout.fillHeight: true; implicitWidth: 1; color: theme.main.border }

            // List
            Rectangle {
                Layout.fillHeight: true
                Layout.preferredWidth: Math.max(170, frame.width * 0.32)
                color: theme.list.background
                Column {
                    y: 12
                    width: parent.width
                    spacing: 2
                    Text { textFormat: Text.PlainText; x: 14; text: qsTr("All Entries"); font: theme.titleFont; color: theme.list.textPrimary; bottomPadding: 8 }
                    Repeater {
                        model: preview.sample
                        delegate: Rectangle {
                            required property var modelData
                            required property int index
                            x: 6
                            width: parent.width - 12
                            height: theme.entryRowHeight - 6
                            radius: theme.radiusMd
                            color: index === 1 ? theme.list.surfaceSelected : "transparent"
                            Row {
                                x: 10
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: 10
                                Rectangle {
                                    width: theme.avatarSize - 6
                                    height: width
                                    radius: theme.radiusMd
                                    color: Qt.hsla(modelData.hue, 0.45, theme.list.dark ? 0.28 : 0.90, 1)
                                    Text {
                                        textFormat: Text.PlainText
                                        anchors.centerIn: parent
                                        text: modelData.title[0]
                                        font: theme.bodyStrongFont
                                        color: Qt.hsla(modelData.hue, 0.55, theme.list.dark ? 0.80 : 0.32, 1)
                                    }
                                }
                                Column {
                                    anchors.verticalCenter: parent.verticalCenter
                                    Text { textFormat: Text.PlainText; text: modelData.title; font: theme.bodyStrongFont; color: theme.list.textPrimary }
                                    Text {
                                        textFormat: Text.PlainText
                                        visible: theme.showSecondaryLine
                                        text: modelData.user
                                        font: theme.captionFont
                                        color: theme.list.textSecondary
                                    }
                                }
                            }
                        }
                    }
                }
            }
            Rectangle { Layout.fillHeight: true; implicitWidth: 1; color: theme.main.border }

            // Details
            Rectangle {
                Layout.fillHeight: true
                Layout.fillWidth: true
                color: theme.details.background
                Column {
                    x: 18
                    y: 18
                    width: parent.width - 36
                    spacing: 12
                    Row {
                        spacing: 10
                        Rectangle {
                            width: 36; height: 36; radius: theme.radiusLg
                            color: Qt.hsla(0.42, 0.45, theme.details.dark ? 0.28 : 0.90, 1)
                            Text { textFormat: Text.PlainText; anchors.centerIn: parent; text: "D"; font: theme.titleFont; color: Qt.hsla(0.42, 0.55, theme.details.dark ? 0.80 : 0.32, 1) }
                        }
                        Text { textFormat: Text.PlainText; anchors.verticalCenter: parent.verticalCenter; text: "Demo Bank"; font: theme.headlineFont; color: theme.details.textPrimary }
                    }
                    Rectangle {
                        width: parent.width
                        height: 112
                        radius: theme.radiusLg
                        color: theme.details.surface
                        border.width: 1
                        border.color: theme.details.border
                        Column {
                            x: 14
                            y: 10
                            spacing: 10
                            Column {
                                Text { textFormat: Text.PlainText; text: qsTr("Username"); font: theme.captionFont; color: theme.details.cardTextSecondary }
                                Text { textFormat: Text.PlainText; text: "customer-0042"; font: theme.bodyFont; color: theme.details.cardText }
                            }
                            Column {
                                Text { textFormat: Text.PlainText; text: qsTr("Password"); font: theme.captionFont; color: theme.details.cardTextSecondary }
                                Text { textFormat: Text.PlainText; text: "••••••••••"; font: theme.bodyFont; color: theme.details.cardText }
                            }
                        }
                    }
                    Row {
                        spacing: 8
                        Rectangle {
                            width: saveText.implicitWidth + 24; height: 30; radius: theme.radiusMd
                            color: theme.details.accent
                            Text { textFormat: Text.PlainText; id: saveText; anchors.centerIn: parent; text: qsTr("Save"); font: theme.bodyStrongFont; color: theme.details.textOnAccent }
                        }
                        Text {
                            textFormat: Text.PlainText
                            anchors.verticalCenter: parent.verticalCenter
                            width: parent.parent.width - saveText.implicitWidth - 32
                            elide: Text.ElideRight
                            text: "https://bank.example.com"
                            font: theme.bodyFont
                            color: theme.details.accent
                        }
                    }
                    Rectangle {
                        width: parent.width
                        height: warn.implicitHeight + 14
                        radius: theme.radiusMd
                        color: theme.details.warningSurface
                        Text { textFormat: Text.PlainText; id: warn; x: 10; anchors.verticalCenter: parent.verticalCenter; text: qsTr("This entry expires soon."); font: theme.captionFont; color: theme.details.warning }
                    }
                }
            }
        }
    }
}
