// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickChrome for the contract.

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Tab strip of the open databases, above the view. Only shown when the databases are set to be tabs
// (QuickChrome::databaseTabs); otherwise they are a menu in the sidebar and the toolbar has no height.
// Everything else that used to be here now lives in the view: the search and New Entry in the entry list,
// the database actions in the menu of the sidebar.
Rectangle {
    id: bar
    objectName: "modernQuickTopBar"
    readonly property var pal: theme.main
    color: pal.background

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 10
        anchors.rightMargin: 10
        spacing: 4

        // Open databases; a single one is shown too, so that it can be closed from here
        ListView {
            id: tabStrip
            objectName: "modernQuickTabs"
            visible: chrome.tabs.length > 0
            Layout.fillWidth: true
            Layout.preferredHeight: 32
            orientation: ListView.Horizontal
            spacing: 2
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: chrome.tabs
            delegate: AbstractButton {
                id: tab
                required property var modelData
                required property int index
                readonly property bool current: index === chrome.currentTab
                // The database's own color, when it has one
                readonly property bool tinted: /^#[0-9a-fA-F]{6}$/.test(modelData.color || "")
                readonly property color tone: tinted ? modelData.color : bar.pal.accent
                objectName: "modernQuickTab"
                height: 32
                width: Math.min(220, tabRow.implicitWidth + 12)
                hoverEnabled: true
                text: modelData.title
                Accessible.name: modelData.modified ? qsTr("%1, unsaved changes").arg(modelData.title) : modelData.title
                Accessible.role: Accessible.PageTab
                Accessible.selected: current
                onClicked: chrome.selectTab(index)
                background: Rectangle {
                    radius: theme.radiusMd
                    color: tab.current ? Qt.rgba(tab.tone.r, tab.tone.g, tab.tone.b, bar.pal.dark ? 0.22 : 0.12)
                                       : tab.hovered ? bar.pal.surfaceHover : "transparent"
                }
                contentItem: Row {
                    id: tabRow
                    spacing: 6
                    leftPadding: 4
                    // A color dot for an open database (a detailed icon turns to mush at this size), a
                    // lock for a locked one
                    Item {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 14
                        height: 14
                        readonly property color ink: tab.tinted || tab.current ? tab.tone : bar.pal.textTertiary
                        ModernIcon {
                            anchors.centerIn: parent
                            visible: tab.modelData.locked === true
                            name: "lock"
                            size: 14
                            color: parent.ink
                        }
                        Rectangle {
                            anchors.centerIn: parent
                            visible: tab.modelData.locked !== true
                            width: 9
                            height: 9
                            radius: 4.5
                            color: parent.ink
                        }
                    }
                    Text {
                        textFormat: Text.PlainText
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.min(implicitWidth, 150)
                        text: tab.modelData.title
                        elide: Text.ElideMiddle
                        font: tab.current ? theme.bodyStrongFont : theme.bodyFont
                        color: tab.current ? bar.pal.textPrimary : bar.pal.textSecondary
                    }
                    // Unsaved changes
                    Rectangle {
                        objectName: "modernQuickTabModified"
                        visible: tab.modelData.modified === true
                        anchors.verticalCenter: parent.verticalCenter
                        width: 7
                        height: 7
                        radius: 3.5
                        color: bar.pal.warning
                    }
                    IconButton {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 20
                        height: 20
                        objectName: "modernQuickTabClose"
                        iconName: "x"
                        iconSize: 11
                        pal: bar.pal
                        opacity: tab.hovered || tab.current ? 1 : 0
                        text: qsTr("Close %1").arg(tab.modelData.title)
                        tipEnabled: false
                        onClicked: chrome.closeTab(tab.index)
                    }
                }
            }
        }

        IconButton {
            objectName: "modernQuickTabOpen"
            iconName: "plus"
            pal: bar.pal
            text: qsTr("Open database")
            tipEnabled: false
            onClicked: chrome.trigger("actionDatabaseOpen")
        }
    }

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 1
        color: bar.pal.border
    }
}
