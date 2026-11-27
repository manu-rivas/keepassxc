// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickBridge for the contract.

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Root of the Qt Quick database view: sidebar | entries | details, plus the copy toast
Rectangle {
    id: root
    objectName: "modernQuickRoot"
    color: theme.main.background

    SplitView {
        id: split
        objectName: "modernQuickSplit"
        anchors.fill: parent
        orientation: Qt.Horizontal
        handle: Rectangle {
            implicitWidth: 1
            color: theme.main.border
        }

        Sidebar {
            id: sidebar
            SplitView.preferredWidth: 240
            SplitView.minimumWidth: 180
        }
        EntryList {
            SplitView.preferredWidth: 340
            SplitView.minimumWidth: 240
        }
        EntryDetails {
            SplitView.fillWidth: true
            SplitView.minimumWidth: 320
        }
    }

    // Full pages (reports, settings) cover the entry list and details; the sidebar stays usable
    Loader {
        id: pageLoader
        objectName: "modernQuickPageLoader"
        x: sidebar.width + 1
        width: parent.width - x
        height: parent.height
        active: kpxc.page.length > 0
        sourceComponent: kpxc.page === "reports" && kpxc.reports ? reportsPage
                       : kpxc.page === "databaseSettings" && kpxc.databaseSettings ? databaseSettingsPage
                       : kpxc.page === "settings" && kpxc.settings ? settingsPage
                       : kpxc.page === "appearance" && kpxc.appearance ? appearancePage : null
    }
    Component {
        id: appearancePage
        AppearancePage { appearance: kpxc.appearance }
    }
    Component {
        id: settingsPage
        Settings { settings: kpxc.settings }
    }
    Component {
        id: databaseSettingsPage
        DatabaseSettings { settings: kpxc.databaseSettings }
    }
    Component {
        id: reportsPage
        Reports { reports: kpxc.reports }
    }

    // Entry and group context menus: a mirror of MainWindow's menus (see QuickContextMenu)
    ModernMenu {
        id: contextMenu
        objectName: "modernQuickContextMenu"
        onPicked: (id) => kpxc.triggerMenuItem(id)
        onClosed: kpxc.contextMenuClosed()
    }
    Connections {
        target: kpxc
        function onContextMenuRequested(items, scenePos) { contextMenu.show(items, scenePos) }
        function onContextMenuDismissed() { contextMenu.close() }
    }

    CopyToast {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 24
    }
}
