// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickBridge for the contract.

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Rectangle {
    id: panel
    objectName: "modernQuickEntryList"
    readonly property var pal: theme.list
    color: pal.background

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Header: current group / search, entry count, new entry
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 48
            Layout.leftMargin: 16
            Layout.rightMargin: 10
            spacing: 8
            Text {
                text: kpxc.listTitle
                font: theme.titleFont
                color: panel.pal.textPrimary
                elide: Text.ElideRight
                Layout.maximumWidth: panel.width - 110
            }
            Rectangle {
                visible: entries.count > 0
                radius: height / 2
                implicitHeight: 18
                implicitWidth: countLabel.implicitWidth + 12
                color: panel.pal.surfaceHover
                Text {
                    id: countLabel
                    anchors.centerIn: parent
                    text: entries.count
                    font: theme.captionFont
                    color: panel.pal.textSecondary
                }
            }
            Item { Layout.fillWidth: true }
            IconButton {
                objectName: "modernQuickNewEntry"
                iconName: "plus"
                text: qsTr("New Entry")
                pal: panel.pal
                onClicked: kpxc.newEntry()
            }
        }

        ListView {
            id: entries
            objectName: "modernQuickEntries"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: kpxc.entryModel
            currentIndex: kpxc.currentRow
            keyNavigationEnabled: false
            focus: true
            activeFocusOnTab: true
            boundsBehavior: Flickable.StopAtBounds
            topMargin: 4
            bottomMargin: 8
            highlightMoveDuration: 0
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
            Accessible.role: Accessible.List
            Accessible.name: qsTr("Entries")

            onCurrentIndexChanged: if (currentIndex >= 0) positionViewAtIndex(currentIndex, ListView.Contain)
            Keys.onUpPressed: kpxc.selectEntry(Math.max(0, currentIndex - 1))
            Keys.onDownPressed: kpxc.selectEntry(Math.min(count - 1, currentIndex + 1))
            Keys.onReturnPressed: kpxc.editEntry(currentIndex)

            delegate: Item {
                id: entryRow
                required property int index
                required property string title
                required property string secondary
                required property string avatar
                required property bool expired
                required property bool hasTotp
                required property bool hasAttachments
                readonly property bool isCurrent: ListView.isCurrentItem

                width: entries.width
                height: theme.entryRowHeight
                Accessible.role: Accessible.ListItem
                Accessible.name: title

                HoverHandler { id: rowHover }
                TapHandler {
                    onTapped: { entries.forceActiveFocus(); kpxc.selectEntry(entryRow.index) }
                    onDoubleTapped: kpxc.editEntry(entryRow.index)
                }

                Rectangle {
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.rightMargin: 8
                    anchors.topMargin: 1
                    anchors.bottomMargin: 1
                    radius: theme.radiusMd
                    color: entryRow.isCurrent ? (entries.activeFocus ? panel.pal.surfaceSelected
                                                                     : panel.pal.surfaceSelectedInactive)
                                              : rowHover.hovered ? panel.pal.surfaceHover : "transparent"
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 18
                    anchors.rightMargin: 16
                    spacing: 12

                    Image {
                        Layout.preferredWidth: theme.avatarSize
                        Layout.preferredHeight: theme.avatarSize
                        sourceSize: Qt.size(theme.avatarSize * Screen.devicePixelRatio,
                                            theme.avatarSize * Screen.devicePixelRatio)
                        // Avatar colors depend on the theme: the revision makes it a new image after a change
                        source: entryRow.avatar ? "image://modern/" + entryRow.avatar + "/" + theme.revision : ""
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1
                        Text {
                            Layout.fillWidth: true
                            text: entryRow.title
                            font: theme.bodyStrongFont
                            color: entryRow.expired ? panel.pal.textTertiary : panel.pal.textPrimary
                            elide: Text.ElideRight
                        }
                        Text {
                            Layout.fillWidth: true
                            visible: theme.showSecondaryLine && text.length > 0
                            text: entryRow.secondary
                            font: theme.captionFont
                            color: panel.pal.textSecondary
                            elide: Text.ElideRight
                        }
                    }
                    // Quick copy on hover (requests only: the existing copy slots handle the clipboard)
                    Row {
                        visible: rowHover.hovered
                        spacing: 0
                        IconButton {
                            iconName: "user"
                            text: qsTr("Copy username")
                            pal: panel.pal
                            onClicked: kpxc.copyUsername(entryRow.index)
                        }
                        IconButton {
                            iconName: "key"
                            text: qsTr("Copy password")
                            pal: panel.pal
                            onClicked: kpxc.copyPassword(entryRow.index)
                        }
                    }
                    Row {
                        visible: !rowHover.hovered
                        spacing: 4
                        ModernIcon { visible: entryRow.hasTotp; name: "clock"; size: 13; color: panel.pal.textTertiary }
                        ModernIcon { visible: entryRow.hasAttachments; name: "paperclip"; size: 13; color: panel.pal.textTertiary }
                    }
                }
            }
        }
    }

    EmptyState {
        anchors.fill: parent
        anchors.topMargin: 48
        visible: entries.count === 0
        pal: panel.pal
        iconName: kpxc.searchActive && !kpxc.allEntriesActive ? "search" : "key"
        title: kpxc.searchActive && !kpxc.allEntriesActive ? qsTr("No results")
                                                          : qsTr("No entries yet")
        message: kpxc.searchActive && !kpxc.allEntriesActive ? qsTr("Try a different search term.")
                                                            : qsTr("Entries you add to this group appear here.")
        actionText: kpxc.searchActive && !kpxc.allEntriesActive ? qsTr("Clear search") : qsTr("New Entry")
        onActionTriggered: kpxc.searchActive && !kpxc.allEntriesActive ? kpxc.clearSearch() : kpxc.newEntry()
    }
}
