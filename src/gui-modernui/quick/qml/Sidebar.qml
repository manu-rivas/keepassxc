// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickBridge for the contract.

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Rectangle {
    id: sidebar
    // Bumped whenever the database reports a change: group colors are read again
    property int colorsRevision: 0
    Connections {
        target: kpxc
        function onDatabaseChanged() { sidebar.colorsRevision++ }
    }
    objectName: "modernQuickSidebar"
    readonly property var pal: theme.sidebar
    color: pal.background

    component SectionHeader: Text {
        textFormat: Text.PlainText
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

        // The database on screen: switching, opening and closing databases, and its lock
        RowLayout {
            Layout.fillWidth: true
            spacing: 2
            DatabaseSwitcher {
                Layout.fillWidth: true
                pal: sidebar.pal
            }
            IconButton {
                objectName: "modernQuickMainMenu"
                visible: chrome.menuButton
                iconName: "more"
                text: qsTr("Menu")
                pal: sidebar.pal
                onClicked: chrome.showMainMenu()
            }
            IconButton {
                objectName: "modernQuickLock"
                iconName: "lock"
                text: qsTr("Lock database")
                pal: sidebar.pal
                onClicked: kpxc.lock()
            }
        }
        Item { implicitHeight: 8 }

        NavItem {
            Layout.fillWidth: true
            iconName: "layers"
            objectName: "modernQuickSidebarAll"
            text: qsTr("All Entries")
            selected: kpxc.allEntriesActive && kpxc.page.length === 0
            onClicked: kpxc.showAllEntries()
        }
        NavItem {
            Layout.fillWidth: true
            iconName: "star"
            objectName: "modernQuickSidebarFavorites"
            text: qsTr("Favorites")
            selected: kpxc.favoritesActive && kpxc.page.length === 0
            onClicked: kpxc.showFavorites()
        }
        NavItem {
            Layout.fillWidth: true
            iconName: "activity"
            objectName: "modernQuickSidebarReports"
            text: qsTr("Database Reports")
            selected: kpxc.page === "reports"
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

        // The root group: every database has exactly one, and all groups are inside it. Its groups are the
        // first level of the tree below; this row is the group itself (the entries that are in no group).
        NavItem {
            id: rootRow
            objectName: "modernQuickRootGroup"
            Layout.fillWidth: true
            iconName: "folder"
            text: kpxc.rootGroupName
            selected: kpxc.rootGroupSelected && kpxc.page.length === 0
            onClicked: kpxc.selectRootGroup()
            TapHandler {
                acceptedButtons: Qt.RightButton
                onTapped: (point) => kpxc.showGroupContextMenu(kpxc.rootGroupIndex(), point.scenePosition)
            }
            // Drop an entry here to take it out of its group
            DropArea {
                id: rootDrop
                anchors.fill: parent
                keys: ["kpxc-entry"]
                onDropped: (event) => {
                    const copy = (event.modifiers & Qt.AltModifier) !== 0
                    if (kpxc.moveEntryToGroup(event.source.entryRow, kpxc.rootGroupIndex(), copy))
                        event.accept(copy ? Qt.CopyAction : Qt.MoveAction)
                }
            }
            Rectangle {
                anchors.fill: parent
                visible: rootDrop.containsDrag
                radius: theme.radiusMd
                color: Qt.rgba(sidebar.pal.accent.r, sidebar.pal.accent.g, sidebar.pal.accent.b, 0.18)
                border.width: 1.5
                border.color: sidebar.pal.accent
            }
        }

        // Groups: the existing GroupModel and its selection model (selecting here selects in Classic too)
        ListView {
            id: groups
            objectName: "modernQuickGroups"
            // The group tree as a list (see QuickGroupListModel): the groups inside the root group are the
            // first level, the groups of an expanded group follow it
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 80
            clip: true
            model: kpxc.groupList
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
            ScrollFade { flickable: groups; color: sidebar.pal.background }
            function toggle(row) { kpxc.groupList.toggle(row) }

            delegate: Item {
                id: groupRow
                required property bool expanded
                required property bool hasChildren
                required property int depth
                required property int index
                required property bool current
                required property string display
                required property var groupIndex
                // Changes with the group (its icon, its color), so both are asked for again
                required property int revision
                readonly property int row: index
                readonly property bool selected: current
                readonly property int decoration: revision

                width: groups.width
                height: theme.sidebarRowHeight
                readonly property bool active: current || selected
                readonly property var modelIndex: groupIndex
                Accessible.role: Accessible.TreeItem
                Accessible.name: display

                Rectangle {
                    anchors.fill: parent
                    anchors.topMargin: 1
                    anchors.bottomMargin: 1
                    radius: theme.radiusMd
                    color: drop.containsDrag ? Qt.rgba(sidebar.pal.accent.r, sidebar.pal.accent.g, sidebar.pal.accent.b, 0.18)
                         : groupRow.active ? sidebar.pal.surfaceSelected
                         : hover.hovered ? sidebar.pal.surfaceHover : "transparent"
                    border.width: drop.containsDrag ? 1.5 : (groupRow.active && groups.activeFocus ? 1.5 : 0)
                    border.color: drop.containsDrag ? sidebar.pal.accent : sidebar.pal.focusRing
                    Behavior on color { ColorAnimation { duration: 100 } }
                }
                HoverHandler { id: hover }
                TapHandler {
                    onTapped: {
                        groups.forceActiveFocus()
                        kpxc.groupList.select(groupRow.row)
                    }
                    onDoubleTapped: groups.toggle(groupRow.row)
                }
                // Existing group context menu (new, edit, delete, sort...)
                TapHandler {
                    acceptedButtons: Qt.RightButton
                    onTapped: (point) => kpxc.showGroupContextMenu(groupRow.modelIndex, point.scenePosition)
                }
                // Drop an entry here to move it (hold Option/Alt to copy), through GroupModel's drop handling
                DropArea {
                    id: drop
                    anchors.fill: parent
                    keys: ["kpxc-entry"]
                    onDropped: (event) => {
                        const copy = (event.modifiers & Qt.AltModifier) !== 0
                        if (kpxc.moveEntryToGroup(event.source.entryRow, groupRow.modelIndex, copy))
                            event.accept(copy ? Qt.CopyAction : Qt.MoveAction)
                    }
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
                            textFormat: Text.PlainText
                            anchors.centerIn: parent
                            visible: groupRow.hasChildren
                            text: "›"
                            rotation: groupRow.expanded ? 90 : 0
                            font.pixelSize: 15
                            color: sidebar.pal.textTertiary
                            Behavior on rotation { NumberAnimation { duration: 120 } }
                        }
                        TapHandler { onTapped: groups.toggle(groupRow.row) }
                    }
                    Image {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 16
                        height: 16
                        sourceSize: Qt.size(16 * Screen.devicePixelRatio, 16 * Screen.devicePixelRatio)
                        source: {
                            groupRow.decoration // dependency: re-evaluated when the group changes
                            return "image://modern/" + kpxc.groupIcon(groupRow.modelIndex)
                        }
                    }
                    // The group's own color (set in the group editor), as a dot: readable on any theme
                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        visible: groupName.own.length > 0
                        width: 8
                        height: 8
                        radius: 4
                        color: groupName.own.length > 0 ? groupName.own : "transparent"
                    }
                    Text {
                        id: groupName
                        textFormat: Text.PlainText
                        anchors.verticalCenter: parent.verticalCenter
                        width: groups.width - x - 40
                        text: groupRow.display
                        elide: Text.ElideRight
                        font: groupRow.active ? theme.bodyStrongFont : theme.bodyFont
                        readonly property string own: {
                            groupRow.decoration // dependency: re-evaluated when the group changes
                            sidebar.colorsRevision
                            return kpxc.groupColor(groupRow.modelIndex)
                        }
                        color: sidebar.pal.textPrimary
                    }
                }
            }

            // Keyboard, as a tree: up and down between the rows, right expands, left collapses or goes to
            // the parent group
            Keys.onPressed: (event) => {
                const list = kpxc.groupList
                const r = list.currentRow
                if (event.key === Qt.Key_Down) {
                    if (r < 0) list.select(0)
                    else if (r < count - 1) list.select(r + 1)
                    event.accepted = true
                } else if (event.key === Qt.Key_Up) {
                    if (r < 0) list.select(0)
                    else if (r > 0) list.select(r - 1)
                    event.accepted = true
                } else if (event.key === Qt.Key_Right && r >= 0) {
                    list.setExpanded(r, true)
                    event.accepted = true
                } else if (event.key === Qt.Key_Left && r >= 0) {
                    const item = itemAtIndex(r)
                    if (item && item.expanded && item.hasChildren) list.setExpanded(r, false)
                    else if (list.parentRow(r) >= 0) list.select(list.parentRow(r))
                    event.accepted = true
                }
            }
            activeFocusOnTab: true
            keyNavigationEnabled: false
            Connections {
                target: kpxc.groupList
                function onCurrentRowChanged() {
                    if (kpxc.groupList.currentRow >= 0)
                        groups.positionViewAtIndex(kpxc.groupList.currentRow, ListView.Contain)
                }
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
            ScrollFade { flickable: tags; color: sidebar.pal.background }
            delegate: NavItem {
                id: tagRow
                required property int index
                required property var model
                objectName: "modernQuickTag_" + index
                width: tags.width
                visible: !kpxc.isRedundantTag(index)
                height: visible ? implicitHeight : 0
                iconName: "tag"
                text: model.display
                selected: kpxc.activeTagRow === index && kpxc.page.length === 0
                iconColor: (Object.prototype.hasOwnProperty.call(kpxc.tagColors, model.display) ? kpxc.tagColors[model.display] : "")
                onClicked: kpxc.activateTag(index)
                // Right click: color and removal (tags), removal (saved searches)
                TapHandler {
                    acceptedButtons: Qt.RightButton
                    onTapped: (point) => tagMenu.openFor(tagRow.index, tagRow.model.display, tagRow,
                                                         point.position)
                }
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
            iconName: "dice"
            objectName: "modernQuickSidebarGenerator"
            text: qsTr("Password Generator")
            onClicked: chrome.openGenerator()
        }
        NavItem {
            Layout.fillWidth: true
            iconName: "gear"
            objectName: "modernQuickSidebarDatabaseSettings"
            text: qsTr("Database Settings")
            selected: kpxc.page === "databaseSettings"
            onClicked: kpxc.openDatabaseSettings()
        }
        NavItem {
            Layout.fillWidth: true
            iconName: "palette"
            objectName: "modernQuickSidebarAppearance"
            text: qsTr("Appearance")
            selected: kpxc.page === "appearance"
            onClicked: kpxc.openAppearance()
        }
        NavItem {
            Layout.fillWidth: true
            iconName: "sliders"
            objectName: "modernQuickSidebarSettings"
            text: qsTr("Settings")
            selected: kpxc.page === "settings"
            onClicked: kpxc.openSettings()
        }
    }

    // Tag menu: a color for the tag (kept in the database) and the standard removal
    Popup {
        id: tagMenu
        objectName: "modernQuickTagMenu"
        property int row: -1
        property string tag
        property string kind
        readonly property var colors: ["#e5484d", "#f76b15", "#ffc53d", "#46a758", "#12a594", "#0090ff",
                                       "#3e63dd", "#8e4ec6", "#d6409f", "#8d8d86"]
        function openFor(row, tag, item, position) {
            tagMenu.row = row
            tagMenu.tag = tag
            tagMenu.kind = kpxc.tagKind(row)
            if (tagMenu.kind === "default")
                return
            const at = item.mapToItem(tagMenu.parent, position.x, position.y)
            tagMenu.x = Math.min(at.x, tagMenu.parent.width - tagMenu.width - 8)
            tagMenu.y = Math.min(at.y, tagMenu.parent.height - tagMenu.implicitHeight - 8)
            tagMenu.open()
        }
        function pick(color) {
            kpxc.setTagColor(tagMenu.tag, color)
            tagMenu.close()
        }
        // The height is only final once the content is laid out: keep the menu inside the window
        function clamp() {
            if (tagMenu.visible && tagMenu.parent)
                tagMenu.y = Math.max(8, Math.min(tagMenu.y, tagMenu.parent.height - tagMenu.height - 8))
        }
        onOpened: clamp()
        onHeightChanged: clamp()
        parent: Overlay.overlay
        width: 236
        padding: 12
        modal: false
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        background: Rectangle {
            radius: theme.radiusLg + 2
            color: theme.main.surface
            border.width: 1
            border.color: theme.main.border
        }
        contentItem: Column {
            spacing: 10
            Text {
                textFormat: Text.PlainText
                width: parent.width
                text: tagMenu.tag
                font: theme.bodyStrongFont
                color: theme.main.textPrimary
                elide: Text.ElideRight
            }
            Column {
                visible: tagMenu.kind === "tag"
                width: parent.width
                spacing: 8
                Text { textFormat: Text.PlainText; text: qsTr("Color"); font: theme.captionFont; color: theme.main.textSecondary }
                Grid {
                    columns: 5
                    spacing: 8
                    Repeater {
                        model: tagMenu.colors
                        delegate: AbstractButton {
                            id: colorButton
                            required property string modelData
                            required property int index
                            objectName: "modernQuickTagColor_" + index
                            readonly property bool current: (Object.prototype.hasOwnProperty.call(kpxc.tagColors, tagMenu.tag) ? kpxc.tagColors[tagMenu.tag] : "") === modelData
                            width: 32
                            height: 32
                            hoverEnabled: true
                            Accessible.name: qsTr("Color %1").arg(modelData)
                            Accessible.role: Accessible.RadioButton
                            Accessible.checked: current
                            onClicked: tagMenu.pick(modelData)
                            background: Item {
                                Rectangle {
                                    anchors.fill: parent
                                    radius: width / 2
                                    color: "transparent"
                                    border.width: colorButton.current || colorButton.visualFocus ? 2 : 0
                                    border.color: theme.main.textPrimary
                                }
                                Rectangle {
                                    anchors.fill: parent
                                    anchors.margins: 4
                                    radius: width / 2
                                    color: colorButton.modelData
                                    scale: colorButton.hovered ? 1.08 : 1
                                }
                            }
                            contentItem: Item {}
                        }
                    }
                }
                Row {
                    spacing: 8
                    TextButton {
                        objectName: "modernQuickTagColorOther"
                        text: qsTr("Other…")
                        iconName: "palette"
                        onClicked: {
                            const color = kpxc.pickTagColor(tagMenu.tag, (Object.prototype.hasOwnProperty.call(kpxc.tagColors, tagMenu.tag) ? kpxc.tagColors[tagMenu.tag] : ""))
                            if (color.length > 0)
                                tagMenu.pick(color)
                        }
                    }
                    TextButton {
                        objectName: "modernQuickTagColorNone"
                        visible: (Object.prototype.hasOwnProperty.call(kpxc.tagColors, tagMenu.tag) ? kpxc.tagColors[tagMenu.tag] : "").length > 0
                        text: qsTr("No color")
                        onClicked: tagMenu.pick("")
                    }
                }
                Rectangle { width: parent.width; height: 1; color: theme.main.border }
            }
            TextButton {
                objectName: "modernQuickTagRemove"
                text: tagMenu.kind === "search" ? qsTr("Remove Search") : qsTr("Remove Tag")
                iconName: "trash"
                onClicked: {
                    const row = tagMenu.row
                    tagMenu.close()
                    Qt.callLater(() => kpxc.removeTagRow(row))
                }
            }
        }
    }
}
