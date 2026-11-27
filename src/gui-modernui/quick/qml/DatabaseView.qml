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

    CopyToast {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 24
    }
}
