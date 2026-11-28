// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickStartScreen for the contract.

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Start screen, shown when no database is open: the recent databases, and creating, opening or importing
// one. Every action is the standard WelcomeWidget's.
Rectangle {
    id: page
    objectName: "modernQuickStartRoot"
    readonly property var pal: theme.main
    readonly property var recent: start ? start.recent : []
    readonly property color tone: pal.accent
    function lum(c) { return 0.299 * c.r + 0.587 * c.g + 0.114 * c.b }
    // The card is the lighter of the two surfaces of the theme, the page the other one
    readonly property bool surfaceIsLighter: lum(pal.surface) >= lum(pal.content)
    readonly property color cardColor: surfaceIsLighter ? pal.surface : pal.content
    color: surfaceIsLighter ? pal.content : pal.surface

    function focusFirst() {
        if (recentList.count > 0) {
            recentList.currentIndex = 0
            recentList.forceActiveFocus()
        } else {
            newButton.forceActiveFocus()
        }
    }

    ModernMenu {
        id: recentMenu
        objectName: "modernQuickStartRecentMenu"
        pal: page.pal
        property string path
        onPicked: (id) => {
            if (id === 1) start.openRecent(path)
            else if (id === 2) start.showRecentFolder(path)
            else if (id === 3) start.copyRecentPath(path)
            else if (id === 4) start.forgetRecent(path)
        }
    }

    Connections {
        target: start
        function onShown() { Qt.callLater(page.focusFirst) }
    }

    // Same backdrop as the unlock screen, in the accent color
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: Qt.rgba(page.tone.r, page.tone.g, page.tone.b, page.pal.dark ? 0.22 : 0.16) }
            GradientStop { position: 1.0; color: Qt.rgba(page.tone.r, page.tone.g, page.tone.b, page.pal.dark ? 0.05 : 0.04) }
        }
    }
    Item {
        anchors.fill: parent
        clip: true
        Rectangle {
            width: Math.max(parent.width, parent.height) * 0.7
            height: width
            radius: width / 2
            x: -width * 0.35
            y: -height * 0.45
            color: Qt.rgba(page.tone.r, page.tone.g, page.tone.b, page.pal.dark ? 0.10 : 0.09)
        }
        Rectangle {
            width: Math.max(parent.width, parent.height) * 0.55
            height: width
            radius: width / 2
            x: parent.width - width * 0.6
            y: parent.height - height * 0.5
            color: Qt.rgba(page.tone.r, page.tone.g, page.tone.b, page.pal.dark ? 0.08 : 0.07)
        }
    }

    Item {
        id: stage
        anchors.centerIn: parent
        anchors.verticalCenterOffset: -12
        width: Math.min(520, parent.width - 48)
        height: card.height

        Repeater {
            model: 10
            Rectangle {
                required property int index
                anchors.fill: card
                anchors.leftMargin: -index * 1.5
                anchors.rightMargin: -index * 1.5
                anchors.topMargin: 4 + index
                anchors.bottomMargin: -4 - index * 3.2
                radius: card.radius + index * 2
                color: Qt.rgba(0, 0, 0, page.pal.dark ? 0.045 : 0.012)
            }
        }

        Rectangle {
            id: card
            width: parent.width
            height: column.implicitHeight + 72
            radius: 24
            color: page.cardColor
            border.width: page.pal.dark ? 1 : 0
            border.color: page.pal.border

            ColumnLayout {
                id: column
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 36
                spacing: 16

                // ---- Header
                Image {
                    objectName: "modernQuickStartLogo"
                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredWidth: 80
                    Layout.preferredHeight: 80
                    source: "image://modern/appicon"
                    sourceSize: Qt.size(80 * Screen.devicePixelRatio, 80 * Screen.devicePixelRatio)
                    fillMode: Image.PreserveAspectFit
                    smooth: true
                }
                Text {
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: "KeePassXC"
                    font.family: theme.headlineFont.family
                    font.pixelSize: 24
                    font.weight: Font.DemiBold
                    color: page.pal.textPrimary
                    Accessible.role: Accessible.Heading
                    Accessible.name: text
                }
                Text {
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    Layout.topMargin: -10
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: page.recent.length > 0 ? qsTr("Open a recent database, or start a new one")
                                                 : qsTr("Create a database to store your passwords, or open one you already have")
                    font: theme.bodyFont
                    color: page.pal.textSecondary
                }

                // ---- Recent databases
                Text {
                    textFormat: Text.PlainText
                    visible: page.recent.length > 0
                    Layout.topMargin: 6
                    text: qsTr("Recent databases")
                    font: theme.captionFont
                    color: page.pal.textTertiary
                }
                ListView {
                    id: recentList
                    objectName: "modernQuickStartRecent"
                    visible: page.recent.length > 0
                    Layout.fillWidth: true
                    Layout.topMargin: -8
                    // Up to five rows, then it scrolls
                    Layout.preferredHeight: Math.min(count, 5) * 56 + Math.max(0, Math.min(count, 5) - 1) * spacing
                    spacing: 4
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    keyNavigationEnabled: true
                    activeFocusOnTab: true
                    model: page.recent
                    Accessible.role: Accessible.List
                    Accessible.name: qsTr("Recent databases")
                    Keys.onReturnPressed: if (currentItem) start.openRecent(currentItem.modelData.path)
                    Keys.onEnterPressed: if (currentItem) start.openRecent(currentItem.modelData.path)
                    Keys.onDeletePressed: if (currentItem) start.forgetRecent(currentItem.modelData.path)
                    Keys.onPressed: (event) => {
                        if (event.key === Qt.Key_Backspace && currentItem) {
                            start.forgetRecent(currentItem.modelData.path)
                            event.accepted = true
                        }
                    }
                    ScrollBar.vertical: ScrollBar { policy: recentList.count > 5 ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
                    delegate: AbstractButton {
                        id: row
                        required property var modelData
                        required property int index
                        readonly property bool current: recentList.activeFocus && ListView.isCurrentItem
                        objectName: "modernQuickStartRecentRow"
                        width: ListView.view.width
                        height: 56
                        hoverEnabled: true
                        focusPolicy: Qt.NoFocus
                        text: modelData.name
                        Accessible.name: modelData.name + ", " + modelData.folder
                                         + (modelData.missing ? ", " + qsTr("File not found") : "")
                        Accessible.role: Accessible.ListItem
                        onClicked: start.openRecent(modelData.path)
                        // Right click: the row's menu
                        TapHandler {
                            acceptedButtons: Qt.RightButton
                            onTapped: (point) => {
                                recentMenu.path = row.modelData.path
                                const at = row.mapToItem(null, point.position.x, point.position.y)
                                recentMenu.show([
                                    { id: 1, text: qsTr("Open"), icon: "folder-open", enabled: true, shortcut: "", checkable: false, checked: false },
                                    { id: 2, text: qsTr("Show containing folder"), icon: "folder", enabled: !row.modelData.missing, shortcut: "", checkable: false, checked: false },
                                    { id: 3, text: qsTr("Copy path"), icon: "copy", enabled: true, shortcut: "", checkable: false, checked: false },
                                    { separator: true },
                                    { id: 4, text: qsTr("Remove from the list"), icon: "x", enabled: true, shortcut: "", checkable: false, checked: false }
                                ], at)
                            }
                        }
                        background: Rectangle {
                            radius: theme.radiusLg
                            color: row.down ? page.pal.surfaceSelected
                                            : row.hovered || row.current ? page.pal.surfaceHover : "transparent"
                            border.width: row.current ? 2 : 0
                            border.color: page.pal.focusRing
                        }
                        contentItem: RowLayout {
                            spacing: 12
                            Rectangle {
                                Layout.leftMargin: 8
                                Layout.preferredWidth: 36
                                Layout.preferredHeight: 36
                                radius: 10
                                color: Qt.rgba(page.tone.r, page.tone.g, page.tone.b, page.pal.dark ? 0.22 : 0.12)
                                ModernIcon {
                                    anchors.centerIn: parent
                                    name: row.modelData.missing ? "alert-triangle" : "database"
                                    size: 17
                                    color: row.modelData.missing ? page.pal.warning : page.tone
                                }
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 1
                                Text {
                                    textFormat: Text.PlainText
                                    Layout.fillWidth: true
                                    text: row.modelData.name
                                    elide: Text.ElideRight
                                    font: theme.bodyStrongFont
                                    color: row.modelData.missing ? page.pal.textSecondary : page.pal.textPrimary
                                }
                                Text {
                                    textFormat: Text.PlainText
                                    Layout.fillWidth: true
                                    // A file that is gone says so; opening it still asks the standard code
                                    text: row.modelData.missing ? qsTr("File not found · %1").arg(row.modelData.folder)
                                                                : row.modelData.folder
                                    elide: Text.ElideMiddle
                                    font: theme.captionFont
                                    color: row.modelData.missing ? page.pal.warning : page.pal.textSecondary
                                }
                            }
                            IconButton {
                                objectName: "modernQuickStartForget"
                                Layout.rightMargin: 8
                                iconName: "x"
                                iconSize: 13
                                pal: page.pal
                                opacity: row.hovered || row.current ? 1 : 0
                                text: qsTr("Remove from the list")
                                onClicked: start.forgetRecent(row.modelData.path)
                            }
                        }
                    }
                }

                // ---- Actions
                TextButton {
                    id: newButton
                    objectName: "modernQuickStartNew"
                    Layout.fillWidth: true
                    Layout.topMargin: 6
                    implicitHeight: 44
                    primary: true
                    pal: page.pal
                    iconName: "plus"
                    text: qsTr("Create new database")
                    onClicked: start.newDatabase()
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    TextButton {
                        objectName: "modernQuickStartOpen"
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        implicitHeight: 40
                        pal: page.pal
                        iconName: "folder-open"
                        text: qsTr("Open a file…")
                        onClicked: start.openDatabase()
                    }
                    TextButton {
                        objectName: "modernQuickStartImport"
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        implicitHeight: 40
                        pal: page.pal
                        iconName: "download"
                        text: qsTr("Import…")
                        onClicked: start.importFile()
                    }
                }
            }
        }

        Text {
            textFormat: Text.PlainText
            anchors.top: card.bottom
            anchors.topMargin: 18
            anchors.horizontalCenter: card.horizontalCenter
            text: qsTr("Version %1").arg(start ? start.version : "")
            font: theme.captionFont
            color: page.pal.textTertiary
        }
    }

    // macOS: the page reaches under the title bar, and that strip moves the window
    MouseArea {
        width: parent.width
        height: chrome.titleInset
        visible: height > 0
        z: 9
        onPressed: chrome.moveWindow()
        onDoubleClicked: chrome.zoomWindow()
    }

    // The menus of the window (its menu bar is folded away)
    IconButton {
        objectName: "modernQuickMainMenu"
        visible: chrome.menuButton
        anchors.right: parent.right
        anchors.rightMargin: 14
        y: 12 + chrome.titleInset
        z: 10
        implicitWidth: 32
        implicitHeight: 32
        iconSize: 17
        iconName: "more"
        text: qsTr("Menu")
        pal: theme.main
        onClicked: chrome.showMainMenu()
    }
}
