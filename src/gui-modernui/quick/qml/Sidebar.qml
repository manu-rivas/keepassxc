// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickBridge for the contract.

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQml.Models

Rectangle {
    id: sidebar
    objectName: "modernQuickSidebar"
    readonly property var pal: theme.sidebar
    color: pal.background

    component SectionHeader: Text {
        Layout.fillWidth: true
        Layout.leftMargin: 10
        font: theme.sectionFont
        color: sidebar.pal.textTertiary
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 8
        anchors.topMargin: 12
        anchors.bottomMargin: 12
        spacing: 2

        // Database header with lock action
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 8
            Text {
                Layout.fillWidth: true
                text: kpxc.databaseName
                font: theme.titleFont
                color: sidebar.pal.textPrimary
                elide: Text.ElideRight
                Accessible.name: qsTr("Database name")
            }
            IconButton {
                objectName: "modernQuickLock"
                iconName: "lock"
                text: qsTr("Lock database")
                pal: sidebar.pal
                onClicked: kpxc.lock()
            }
        }
        Item { implicitHeight: 10 }

        NavItem {
            Layout.fillWidth: true
            iconName: "layers"
            text: qsTr("All Entries")
            selected: kpxc.allEntriesActive
            onClicked: kpxc.showAllEntries()
        }
        NavItem {
            Layout.fillWidth: true
            iconName: "activity"
            text: qsTr("Database Reports")
            onClicked: kpxc.openReports()
        }

        Item { implicitHeight: 12 }
        RowLayout {
            Layout.fillWidth: true
            SectionHeader { text: qsTr("Groups").toUpperCase() }
            IconButton {
                iconName: "folder-plus"
                text: qsTr("New group")
                pal: sidebar.pal
                onClicked: kpxc.newGroup()
            }
        }

        // Groups: the existing GroupModel and its selection model (selecting here selects in Classic too)
        TreeView {
            id: groups
            objectName: "modernQuickGroups"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 80
            clip: true
            model: kpxc.groupModel
            selectionModel: kpxc.groupSelectionModel
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            delegate: Item {
                id: groupRow
                required property TreeView treeView
                required property bool expanded
                required property bool hasChildren
                required property int depth
                required property int row
                required property int column
                required property bool current
                required property bool selected
                required property string display

                implicitWidth: groups.width
                implicitHeight: theme.sidebarRowHeight
                readonly property bool active: current || selected

                Rectangle {
                    anchors.fill: parent
                    anchors.topMargin: 1
                    anchors.bottomMargin: 1
                    radius: theme.radiusMd
                    color: groupRow.active ? sidebar.pal.surfaceSelected
                                           : hover.hovered ? sidebar.pal.surfaceHover : "transparent"
                }
                HoverHandler { id: hover }
                TapHandler {
                    onTapped: groups.selectionModel.setCurrentIndex(groups.index(groupRow.row, groupRow.column),
                                                                    ItemSelectionModel.ClearAndSelect)
                    onDoubleTapped: groups.toggleExpanded(groupRow.row)
                }
                Row {
                    anchors.verticalCenter: parent.verticalCenter
                    x: 4 + groupRow.depth * 14
                    spacing: 6
                    Item {
                        width: 14
                        height: 14
                        anchors.verticalCenter: parent.verticalCenter
                        Text {
                            anchors.centerIn: parent
                            visible: groupRow.hasChildren
                            text: groupRow.expanded ? "▾" : "▸"
                            font.pixelSize: 11
                            color: sidebar.pal.textTertiary
                        }
                        TapHandler { onTapped: groups.toggleExpanded(groupRow.row) }
                    }
                    Image {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 16
                        height: 16
                        sourceSize: Qt.size(16 * Screen.devicePixelRatio, 16 * Screen.devicePixelRatio)
                        source: "image://modern/" + kpxc.groupIcon(groups.index(groupRow.row, groupRow.column))
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        width: groups.width - x - 40
                        text: groupRow.display
                        elide: Text.ElideRight
                        font: groupRow.active ? theme.bodyStrongFont : theme.bodyFont
                        color: sidebar.pal.textPrimary
                    }
                }
            }

            function expandTopLevel() {
                if (rows > 0) {
                    expandRecursively(0, 1)
                }
            }
            Component.onCompleted: expandTopLevel()
            Connections {
                target: kpxc
                function onDatabaseChanged() { groups.expandTopLevel() }
            }
        }

        Item { implicitHeight: 8 }
        SectionHeader { text: qsTr("Tags & Searches").toUpperCase() }

        // Tags and saved searches (existing TagModel; clicking runs the existing tag search)
        ListView {
            id: tags
            objectName: "modernQuickTags"
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(contentHeight, 180)
            clip: true
            model: kpxc.tagModel
            boundsBehavior: Flickable.StopAtBounds
            delegate: NavItem {
                required property int index
                required property var model
                width: tags.width
                visible: !kpxc.isRedundantTag(index)
                height: visible ? implicitHeight : 0
                iconName: "tag"
                text: model.display
                onClicked: kpxc.activateTag(index)
            }
        }

        Item { implicitHeight: 8 }
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 1
            color: sidebar.pal.border
        }
        Item { implicitHeight: 4 }
        NavItem {
            Layout.fillWidth: true
            iconName: "gear"
            text: qsTr("Database Settings")
            onClicked: kpxc.openDatabaseSettings()
        }
        NavItem {
            Layout.fillWidth: true
            iconName: "palette"
            text: qsTr("Appearance")
            onClicked: kpxc.openAppearance()
        }
        NavItem {
            Layout.fillWidth: true
            iconName: "sliders"
            text: qsTr("Settings")
            onClicked: kpxc.openSettings()
        }
    }
}
