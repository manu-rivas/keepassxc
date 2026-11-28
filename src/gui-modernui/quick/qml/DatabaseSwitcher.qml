// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickChrome for the contract.

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// The database on screen, as a button that opens the list of open databases (the tabs of the main window),
// the recent ones and the database actions. Of a locked database only what the tab shows is shown: its name
// and its public color. Every row triggers what the main window already does (switch tab, open, save, lock,
// close).
Item {
    id: switcher
    objectName: "modernQuickSwitcher"
    property var pal: theme.sidebar
    // A pill with a border, for pages that have no sidebar (the unlock screen)
    property bool framed: false
    readonly property var tabs: chrome.tabs
    readonly property var current: chrome.currentTab >= 0 && chrome.currentTab < tabs.length
                                   ? tabs[chrome.currentTab] : null
    // With the tab strip on, the databases are switched there
    readonly property bool listsDatabases: !chrome.databaseTabs
    implicitHeight: 44
    implicitWidth: 220

    function act(name) { return chrome.actions[name] || ({ enabled: false, text: "", shortcut: "" }) }
    function tinted(tab) { return !!tab && /^#[0-9a-fA-F]{6}$/.test(tab.color || "") }
    function toneOf(tab) { return tinted(tab) ? tab.color : switcher.pal.accent }
    function run(callback) {
        // The menu closes first: the action may open a dialog or replace this scene
        menu.close()
        Qt.callLater(callback)
    }

    AbstractButton {
        id: button
        objectName: "modernQuickSwitcherButton"
        anchors.fill: parent
        hoverEnabled: true
        focusPolicy: Qt.TabFocus
        text: switcher.current ? switcher.current.title : qsTr("Databases")
        Accessible.name: switcher.listsDatabases ? qsTr("%1, switch database").arg(text)
                                                 : qsTr("%1, database menu").arg(text)
        Accessible.role: Accessible.ButtonMenu
        onClicked: menu.visible ? menu.close() : menu.open()
        background: Rectangle {
            radius: theme.radiusMd
            color: button.down || menu.visible ? switcher.pal.surfaceSelected
                 : button.hovered ? switcher.pal.surfaceHover
                 : switcher.framed ? switcher.pal.surface : "transparent"
            border.width: button.visualFocus ? 2 : switcher.framed ? 1 : 0
            border.color: button.visualFocus ? switcher.pal.focusRing : switcher.pal.border
        }
        contentItem: RowLayout {
            spacing: 10
            // The database's badge: its color, a lock while it is locked
            Rectangle {
                Layout.leftMargin: 8
                Layout.preferredWidth: 28
                Layout.preferredHeight: 28
                radius: theme.radiusMd
                readonly property color tone: switcher.toneOf(switcher.current)
                color: tone
                ModernIcon {
                    anchors.centerIn: parent
                    name: switcher.current && switcher.current.locked === true ? "lock" : "database"
                    size: 16
                    color: 0.299 * parent.tone.r + 0.587 * parent.tone.g + 0.114 * parent.tone.b > 0.6
                           ? "#1d1d1f" : "#ffffff"
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Text {
                        textFormat: Text.PlainText
                        objectName: "modernQuickSwitcherName"
                        Layout.fillWidth: true
                        text: button.text
                        font: theme.bodyStrongFont
                        color: switcher.pal.textPrimary
                        elide: Text.ElideRight
                    }
                    // Unsaved changes
                    Rectangle {
                        objectName: "modernQuickSwitcherModified"
                        visible: !!switcher.current && switcher.current.modified === true
                        Layout.preferredWidth: 7
                        Layout.preferredHeight: 7
                        radius: 3.5
                        color: switcher.pal.warning
                    }
                }
                Text {
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    visible: switcher.listsDatabases && switcher.tabs.length > 1
                    text: qsTr("%n databases open", "", switcher.tabs.length)
                    font: theme.captionFont
                    color: switcher.pal.textSecondary
                    elide: Text.ElideRight
                }
            }
            ModernIcon {
                Layout.rightMargin: 8
                name: "chevrons-vertical"
                size: 14
                color: switcher.pal.textTertiary
            }
        }
    }

    component MenuRow: AbstractButton {
        id: row
        property string iconName
        property string detail
        property string shortcutText
        // Drawn in place of the icon
        property Component badge: null
        default property alias extras: extraRow.data
        width: parent ? parent.width : 0
        implicitHeight: detail.length > 0 ? 42 : 32
        hoverEnabled: true
        focusPolicy: Qt.TabFocus
        opacity: enabled ? 1 : 0.45
        Accessible.name: text
        Accessible.role: Accessible.MenuItem
        background: Rectangle {
            radius: theme.radiusMd
            color: row.enabled && (row.hovered || row.visualFocus) ? theme.main.surfaceHover : "transparent"
        }
        contentItem: RowLayout {
            spacing: 10
            Item {
                Layout.leftMargin: 6
                Layout.preferredWidth: 16
                Layout.preferredHeight: 16
                ModernIcon {
                    anchors.centerIn: parent
                    visible: !row.badge
                    name: row.iconName
                    size: 15
                    color: theme.main.textSecondary
                }
                Loader {
                    anchors.fill: parent
                    sourceComponent: row.badge
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                Text {
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    text: row.text
                    font: theme.bodyFont
                    color: theme.main.textPrimary
                    elide: Text.ElideMiddle
                }
                Text {
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    visible: row.detail.length > 0
                    text: row.detail
                    font: theme.captionFont
                    color: theme.main.textTertiary
                    elide: Text.ElideMiddle
                }
            }
            Row {
                id: extraRow
                spacing: 6
            }
            Text {
                textFormat: Text.PlainText
                visible: row.shortcutText.length > 0
                Layout.rightMargin: 8
                text: row.shortcutText
                font: theme.captionFont
                color: theme.main.textTertiary
            }
        }
    }

    component Divider: Item {
        width: parent ? parent.width : 0
        height: 9
        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            x: 6
            width: parent.width - 12
            height: 1
            color: theme.main.border
        }
    }

    component Heading: Text {
        textFormat: Text.PlainText
        leftPadding: 8
        topPadding: 4
        bottomPadding: 2
        font: theme.sectionFont
        color: theme.main.textTertiary
    }

    Popup {
        id: menu
        objectName: "modernQuickSwitcherMenu"
        y: switcher.height + 4
        width: Math.max(switcher.width, 300)
        padding: 5
        modal: false
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
        background: Item {
            Rectangle {
                anchors.fill: parent
                anchors.margins: -1
                anchors.topMargin: 1
                anchors.bottomMargin: -4
                radius: theme.radiusLg + 3
                color: Qt.rgba(0, 0, 0, theme.dark ? 0.35 : 0.08)
            }
            Rectangle {
                anchors.fill: parent
                radius: theme.radiusLg + 2
                color: theme.main.surface
                border.width: 1
                border.color: theme.main.border
            }
        }
        contentItem: Column {
            spacing: 0

            // Open databases
            Repeater {
                model: switcher.listsDatabases ? switcher.tabs : []
                delegate: MenuRow {
                    id: databaseRow
                    required property var modelData
                    required property int index
                    readonly property bool isCurrent: index === chrome.currentTab
                    objectName: "modernQuickSwitcherDatabase"
                    text: modelData.title
                    detail: modelData.locked === true ? qsTr("Locked") : ""
                    Accessible.name: modelData.locked === true ? qsTr("%1, locked").arg(modelData.title)
                                                               : modelData.title
                    onClicked: switcher.run(() => chrome.selectTab(index))
                    // The color dot of the database, or a lock
                    badge: Item {
                        readonly property color ink: switcher.tinted(databaseRow.modelData) || databaseRow.isCurrent
                                                     ? switcher.toneOf(databaseRow.modelData)
                                                     : theme.main.textTertiary
                        ModernIcon {
                            anchors.centerIn: parent
                            visible: databaseRow.modelData.locked === true
                            name: "lock"
                            size: 14
                            color: parent.ink
                        }
                        Rectangle {
                            anchors.centerIn: parent
                            visible: databaseRow.modelData.locked !== true
                            width: 10
                            height: 10
                            radius: 5
                            color: parent.ink
                        }
                    }
                    Rectangle {
                        visible: databaseRow.modelData.modified === true
                        anchors.verticalCenter: parent.verticalCenter
                        width: 7
                        height: 7
                        radius: 3.5
                        color: theme.main.warning
                    }
                    ModernIcon {
                        visible: databaseRow.isCurrent && !databaseRow.hovered
                        anchors.verticalCenter: parent.verticalCenter
                        name: "check"
                        size: 14
                        color: theme.main.accent
                    }
                    IconButton {
                        objectName: "modernQuickSwitcherClose"
                        visible: databaseRow.hovered
                        anchors.verticalCenter: parent.verticalCenter
                        width: 22
                        height: 22
                        iconName: "x"
                        iconSize: 11
                        pal: theme.main
                        text: qsTr("Close %1").arg(databaseRow.modelData.title)
                        tipEnabled: false
                        onClicked: switcher.run(() => chrome.closeTab(databaseRow.index))
                    }
                }
            }
            Divider { visible: switcher.listsDatabases && switcher.tabs.length > 0 }

            // Recent databases that are not open
            Heading { visible: chrome.recent.length > 0; text: qsTr("Recent").toUpperCase() }
            Repeater {
                model: chrome.recent
                delegate: MenuRow {
                    required property var modelData
                    objectName: "modernQuickSwitcherRecent"
                    iconName: "file"
                    text: modelData.name
                    detail: modelData.folder
                    onClicked: switcher.run(() => chrome.openRecent(modelData.path))
                }
            }
            Divider { visible: chrome.recent.length > 0 }

            MenuRow {
                objectName: "modernQuickSwitcherOpen"
                readonly property var info: switcher.act("actionDatabaseOpen")
                iconName: "folder-open"
                text: info.text
                shortcutText: info.shortcut
                enabled: info.enabled
                onClicked: switcher.run(() => chrome.trigger("actionDatabaseOpen"))
            }
            MenuRow {
                objectName: "modernQuickSwitcherNew"
                readonly property var info: switcher.act("actionDatabaseNew")
                iconName: "plus"
                text: info.text
                shortcutText: info.shortcut
                enabled: info.enabled
                onClicked: switcher.run(() => chrome.trigger("actionDatabaseNew"))
            }

            // The database on screen
            Divider { visible: !!switcher.current }
            MenuRow {
                objectName: "modernQuickSwitcherSave"
                readonly property var info: switcher.act("actionDatabaseSave")
                visible: !!switcher.current && switcher.current.locked !== true
                iconName: "save"
                text: info.text
                shortcutText: info.shortcut
                enabled: info.enabled
                onClicked: switcher.run(() => chrome.trigger("actionDatabaseSave"))
            }
            MenuRow {
                objectName: "modernQuickSwitcherLock"
                readonly property var info: switcher.act("actionLockDatabaseToolbar")
                visible: !!switcher.current && switcher.current.locked !== true
                iconName: "lock"
                text: info.text
                shortcutText: info.shortcut
                enabled: info.enabled
                onClicked: switcher.run(() => chrome.trigger("actionLockDatabaseToolbar"))
            }
            MenuRow {
                objectName: "modernQuickSwitcherCloseCurrent"
                visible: !!switcher.current
                iconName: "x"
                text: qsTr("Close Database")
                onClicked: switcher.run(() => chrome.closeTab(chrome.currentTab))
            }
        }
    }
}
