// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickChrome for the contract.

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Top bar: database actions, open database tabs, search and primary actions. Every button triggers an
// existing MainWindow action; the search field drives the existing SearchWidget.
Rectangle {
    id: bar
    objectName: "modernQuickTopBar"
    readonly property var pal: theme.main
    color: pal.background

    function act(name) { return chrome.actions[name] || ({ enabled: false, text: "", shortcut: "" }) }
    function tip(a) { return a.shortcut.length > 0 ? a.text + "  (" + a.shortcut + ")" : a.text }

    Connections {
        target: chrome
        function onFocusSearchRequested() {
            searchInput.forceActiveFocus()
            searchInput.selectAll()
        }
        function onSearchTextChanged() {
            if (searchInput.text !== chrome.searchText)
                searchInput.text = chrome.searchText
        }
    }

    component BarButton: IconButton {
        id: barButton
        property string actionName
        readonly property var info: bar.act(actionName)
        objectName: "modernQuickTopBar_" + actionName
        pal: bar.pal
        iconSize: 18
        implicitWidth: 34
        implicitHeight: 34
        enabled: info.enabled
        opacity: enabled ? 1 : 0.4
        text: info.text
        tipEnabled: false
        onHoveredChanged: {
            if (hovered) {
                const p = mapToItem(bar, width / 2, height + 6)
                chrome.showToolTip(bar.tip(info), p.x, p.y)
            } else {
                chrome.hideToolTip()
            }
        }
        onClicked: chrome.trigger(actionName)
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 14
        anchors.rightMargin: 14
        spacing: 4

        BarButton { actionName: "actionDatabaseOpen"; iconName: "folder-open" }
        BarButton { actionName: "actionDatabaseSave"; iconName: "save" }
        BarButton { actionName: "actionLockDatabaseToolbar"; iconName: "lock" }

        // Open databases (only when more than one is open)
        ListView {
            id: tabStrip
            objectName: "modernQuickTabs"
            visible: chrome.tabs.length > 1
            Layout.leftMargin: 10
            Layout.preferredHeight: 34
            Layout.preferredWidth: Math.min(contentWidth, bar.width * 0.32)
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
                objectName: "modernQuickTab"
                height: 34
                width: Math.min(200, tabRow.implicitWidth + 12)
                hoverEnabled: true
                text: modelData.title
                Accessible.name: modelData.title
                Accessible.role: Accessible.PageTab
                Accessible.selected: current
                onClicked: chrome.selectTab(index)
                background: Rectangle {
                    radius: theme.radiusMd
                    color: tab.current ? Qt.rgba(bar.pal.accent.r, bar.pal.accent.g, bar.pal.accent.b, bar.pal.dark ? 0.22 : 0.12)
                                       : tab.hovered ? bar.pal.surfaceHover : "transparent"
                }
                contentItem: Row {
                    id: tabRow
                    spacing: 6
                    leftPadding: 4
                    ModernIcon {
                        anchors.verticalCenter: parent.verticalCenter
                        name: tab.modelData.locked ? "lock" : "layers"
                        size: 13
                        color: tab.current ? bar.pal.accent : bar.pal.textSecondary
                    }
                    Text {
                        textFormat: Text.PlainText
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.min(implicitWidth, 130)
                        text: tab.modelData.title
                        elide: Text.ElideMiddle
                        font: tab.current ? theme.bodyStrongFont : theme.bodyFont
                        color: tab.current ? bar.pal.textPrimary : bar.pal.textSecondary
                    }
                    IconButton {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 20
                        height: 20
                        iconName: "plus"
                        rotation: 45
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

        Item { Layout.fillWidth: true }

        // Search (the existing SearchWidget does the work)
        Rectangle {
            id: searchBox
            Layout.preferredWidth: Math.max(220, Math.min(560, bar.width * 0.38))
            Layout.preferredHeight: 34
            radius: theme.radiusMd
            color: bar.pal.surfaceHover
            border.width: searchInput.activeFocus ? 2 : 0
            border.color: bar.pal.focusRing
            opacity: chrome.searchEnabled ? 1 : 0.5
            IconButton {
                id: searchOptions
                objectName: "modernQuickSearchOptions"
                anchors.left: parent.left
                anchors.leftMargin: 4
                anchors.verticalCenter: parent.verticalCenter
                width: 28
                height: 28
                iconName: "search"
                iconSize: 15
                pal: bar.pal
                enabled: chrome.searchEnabled
                text: qsTr("Search options")
                tipEnabled: false
                onClicked: {
                    const p = mapToItem(bar, 0, height + 4)
                    chrome.showSearchOptions(p.x, p.y)
                }
            }
            TextField {
                id: searchInput
                objectName: "modernQuickSearch"
                anchors.left: searchOptions.right
                anchors.right: helpButton.left
                anchors.verticalCenter: parent.verticalCenter
                enabled: chrome.searchEnabled
                padding: 0
                leftPadding: 4
                background: null
                font: theme.bodyFont
                color: bar.pal.textPrimary
                placeholderText: qsTr("Search (%1)…").arg(Qt.platform.os === "osx" ? "⌘F" : "Ctrl+F")
                placeholderTextColor: bar.pal.textTertiary
                selectByMouse: true
                Accessible.name: qsTr("Search")
                onTextEdited: chrome.setSearchText(text)
                onActiveFocusChanged: chrome.searchFocusChanged(activeFocus)
                Keys.onPressed: (event) => {
                    const copyNoSelection = event.matches(StandardKey.Copy) && selectedText.length === 0
                    if (event.key === Qt.Key_Escape || event.key === Qt.Key_Down || event.key === Qt.Key_Return
                            || event.key === Qt.Key_Enter || copyNoSelection) {
                        chrome.searchKey(event.key, event.modifiers)
                        event.accepted = true
                    }
                }
            }
            IconButton {
                id: helpButton
                anchors.right: parent.right
                anchors.rightMargin: 4
                anchors.verticalCenter: parent.verticalCenter
                width: 28
                height: 28
                iconName: "more"
                iconSize: 15
                pal: bar.pal
                enabled: chrome.searchEnabled
                text: qsTr("Search help")
                tipEnabled: false
                onClicked: {
                    const p = mapToItem(bar, width - 360, height + 4)
                    chrome.showSearchHelp(p.x, p.y)
                }
            }
        }

        Item { Layout.fillWidth: true }

        BarButton { actionName: "actionPasswordGenerator"; iconName: "dice" }
        TextButton {
            id: newEntry
            objectName: "modernQuickTopBar_actionEntryNew"
            Layout.leftMargin: 6
            readonly property var info: bar.act("actionEntryNew")
            enabled: info.enabled
            text: qsTr("New Entry")
            iconName: "plus"
            primary: true
            pal: bar.pal
            onClicked: chrome.trigger("actionEntryNew")
        }
    }

}
