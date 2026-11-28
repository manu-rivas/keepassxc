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
                textFormat: Text.PlainText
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
                    textFormat: Text.PlainText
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

        // Found on unlock: entries that have expired or expire soon (instead of opening on that search)
        Rectangle {
            objectName: "modernQuickExpiringNotice"
            visible: kpxc.expiringCount > 0
            Layout.fillWidth: true
            Layout.leftMargin: 10
            Layout.rightMargin: 10
            Layout.bottomMargin: 6
            implicitHeight: 40
            radius: theme.radiusMd
            color: Qt.rgba(panel.pal.warning.r, panel.pal.warning.g, panel.pal.warning.b, 0.14)
            border.width: 1
            border.color: Qt.rgba(panel.pal.warning.r, panel.pal.warning.g, panel.pal.warning.b, 0.45)
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 10
                anchors.rightMargin: 4
                spacing: 6
                ModernIcon { name: "clock"; size: 15; color: panel.pal.warning }
                Text {
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    text: qsTr("%n entries expired or expire soon", "", kpxc.expiringCount)
                    elide: Text.ElideRight
                    font: theme.captionFont
                    color: panel.pal.textPrimary
                }
                TextButton { objectName: "modernQuickExpiringShow"; text: qsTr("Show"); pal: panel.pal; onClicked: kpxc.showExpiring() }
                IconButton { iconName: "x"; text: qsTr("Dismiss"); pal: panel.pal; onClicked: kpxc.dismissExpiring() }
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
            // Mouse drags start entry drag-and-drop instead of flicking; the wheel and scroll bar still scroll
            interactive: false
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
            ScrollFade { flickable: entries; color: panel.pal.background }
            Accessible.role: Accessible.List
            Accessible.name: qsTr("Entries")

            WheelHandler {
                acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                onWheel: (event) => {
                    const delta = event.pixelDelta.y !== 0 ? event.pixelDelta.y : event.angleDelta.y / 2
                    const top = entries.originY - entries.topMargin
                    const bottom = Math.max(top, entries.originY + entries.contentHeight + entries.bottomMargin - entries.height)
                    entries.contentY = Math.max(top, Math.min(bottom, entries.contentY - delta))
                }
            }

            onCurrentIndexChanged: if (currentIndex >= 0) positionViewAtIndex(currentIndex, ListView.Contain)

            // Keyboard: arrows, Home/End, Page Up/Down, Return to edit, type-ahead on titles
            readonly property int pageRows: Math.max(1, Math.floor(height / theme.entryRowHeight) - 1)
            property string typeAhead: ""
            property bool keyboardUsed: false
            Timer { id: typeAheadReset; interval: 900; onTriggered: entries.typeAhead = "" }
            Keys.onPressed: (event) => {
                keyboardUsed = true
                let target = -1
                switch (event.key) {
                case Qt.Key_Up: target = Math.max(0, currentIndex - 1); break
                case Qt.Key_Down: target = Math.min(count - 1, currentIndex + 1); break
                case Qt.Key_Home: target = 0; break
                case Qt.Key_End: target = count - 1; break
                case Qt.Key_PageUp: target = Math.max(0, currentIndex - pageRows); break
                case Qt.Key_PageDown: target = Math.min(count - 1, currentIndex + pageRows); break
                case Qt.Key_Return:
                case Qt.Key_Enter:
                    if (event.modifiers === Qt.NoModifier && currentIndex >= 0) {
                        kpxc.editEntry(currentIndex)
                        event.accepted = true
                    }
                    return
                default:
                    if (event.text.length === 1 && event.text.trim().length === 1
                        && (event.modifiers & ~Qt.ShiftModifier) === 0) {
                        const fresh = typeAhead.length === 0
                        typeAhead += event.text
                        typeAheadReset.restart()
                        target = kpxc.findRow(typeAhead, fresh ? currentIndex + 1 : Math.max(0, currentIndex))
                        event.accepted = true
                        if (target < 0) return
                    } else {
                        return
                    }
                }
                if (target >= 0 && count > 0) kpxc.selectEntry(target)
                event.accepted = true
            }

            delegate: Item {
                id: entryRow
                required property int index
                required property string title
                required property string secondary
                required property string avatar
                required property bool expired
                required property bool hasTotp
                required property bool hasAttachments
                required property string textColor
                required property string backgroundColor
                readonly property bool isCurrent: ListView.isCurrentItem
                // Entry colors (Properties in the editor). Without a text color, text on a colored row is
                // black or white, whichever reads better on it.
                // The model gives "#rrggbb" or nothing; a row being torn down by a model reset has no data left
                readonly property bool tinted: /^#[0-9a-fA-F]{6}$/.test(backgroundColor)
                readonly property color onTint: {
                    const c = Qt.color(tinted ? backgroundColor : "#ffffff")
                    return 0.299 * c.r + 0.587 * c.g + 0.114 * c.b > 0.55 ? "#1d1d1f" : "#f5f5f7"
                }
                readonly property color titleColor: textColor.length > 0 ? textColor
                                                    : tinted ? onTint
                                                    : expired ? panel.pal.textTertiary : panel.pal.textPrimary

                width: entries.width
                height: theme.entryRowHeight
                Accessible.role: Accessible.ListItem
                Accessible.name: title

                HoverHandler { id: rowHover }

                // Drag onto a group in the sidebar to move the entry
                Rectangle {
                    id: dragProxy
                    property int entryRow: entryRow.index
                    width: dragLabel.implicitWidth + 28
                    height: 30
                    radius: 15
                    color: panel.pal.textPrimary
                    visible: Drag.active
                    opacity: 0.92
                    z: 10
                    Drag.active: rowMouse.drag.active
                    Drag.keys: ["kpxc-entry"]
                    Drag.hotSpot.x: 14
                    Drag.hotSpot.y: 15
                    Text {
                        textFormat: Text.PlainText
                        id: dragLabel
                        anchors.centerIn: parent
                        text: entryRow.title
                        font: theme.bodyStrongFont
                        color: panel.pal.content
                    }
                    states: State {
                        when: rowMouse.drag.active
                        ParentChange { target: dragProxy; parent: panel.Window.contentItem }
                    }
                }
                // Click selects, double-click edits, right-click opens the existing entry context menu
                // (copy, auto-type, open URL, clone, move, delete...), dragging starts drag-and-drop.
                MouseArea {
                    id: rowMouse
                    anchors.fill: parent
                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                    drag.target: dragProxy
                    drag.threshold: 6
                    onPressed: (mouse) => {
                        entries.forceActiveFocus()
                        entries.keyboardUsed = false
                        if (mouse.button === Qt.RightButton) {
                            kpxc.showEntryContextMenu(entryRow.index, rowMouse.mapToItem(null, mouse.x, mouse.y))
                        } else {
                            kpxc.selectEntry(entryRow.index)
                            dragProxy.x = mouse.x - dragProxy.Drag.hotSpot.x
                            dragProxy.y = mouse.y - dragProxy.Drag.hotSpot.y
                        }
                    }
                    onDoubleClicked: (mouse) => { if (mouse.button === Qt.LeftButton) kpxc.editEntry(entryRow.index) }
                    onReleased: {
                        if (drag.active)
                            dragProxy.Drag.drop()
                    }
                }

                Rectangle {
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.rightMargin: 8
                    anchors.topMargin: 1
                    anchors.bottomMargin: 1
                    radius: theme.radiusMd
                    // An entry's own background color stays visible when it is selected; the selection is
                    // then shown with an outline
                    color: entryRow.tinted ? (rowHover.hovered || entryRow.isCurrent
                                              ? Qt.darker(entryRow.backgroundColor, 1.08) : entryRow.backgroundColor)
                           : entryRow.isCurrent ? (entries.activeFocus ? panel.pal.surfaceSelected
                                                                       : panel.pal.surfaceSelectedInactive)
                           : rowHover.hovered ? panel.pal.surfaceHover : "transparent"
                    // Focus ring while navigating with the keyboard; outline of a selected colored entry
                    border.width: entryRow.isCurrent && (entryRow.tinted || entries.activeFocus && entries.keyboardUsed)
                                  ? 2 : 0
                    border.color: entryRow.tinted && !(entries.activeFocus && entries.keyboardUsed)
                                  ? panel.pal.accent : panel.pal.focusRing
                    Behavior on color { ColorAnimation { duration: 110 } }

                    // Selection marker: a short accent bar at the leading edge of the current row
                    Rectangle {
                        anchors.left: parent.left
                        anchors.leftMargin: 3
                        anchors.verticalCenter: parent.verticalCenter
                        width: 3
                        height: entryRow.isCurrent ? Math.round(parent.height * 0.42) : 0
                        radius: 1.5
                        color: panel.pal.accent
                        opacity: entryRow.isCurrent ? (entries.activeFocus ? 1 : 0.55) : 0
                        Behavior on height { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
                        Behavior on opacity { NumberAnimation { duration: 120 } }
                    }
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
                            textFormat: Text.PlainText
                            Layout.fillWidth: true
                            text: entryRow.title
                            font: theme.bodyStrongFont
                            color: entryRow.titleColor
                            elide: Text.ElideRight
                        }
                        Text {
                            textFormat: Text.PlainText
                            Layout.fillWidth: true
                            visible: theme.showSecondaryLine && text.length > 0
                            text: entryRow.secondary
                            font: theme.captionFont
                            color: entryRow.textColor.length > 0 || entryRow.tinted ? entryRow.titleColor
                                                                                   : panel.pal.textSecondary
                            opacity: entryRow.textColor.length > 0 || entryRow.tinted ? 0.75 : 1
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
