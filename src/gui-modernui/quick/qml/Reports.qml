// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickReports for the contract.

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Database reports page: health check, statistics, passkeys and browser statistics
Rectangle {
    id: view
    objectName: "modernQuickReports"
    required property var reports
    readonly property var pal: theme.details
    property string tab: "health"
    color: pal.background

    Keys.onEscapePressed: kpxc.closePage()
    Component.onCompleted: forceActiveFocus()

    function qualityLabel(quality) {
        switch (quality) {
        case 0: return qsTr("Bad")
        case 1: return qsTr("Poor")
        case 2: return qsTr("Weak")
        case 3: return qsTr("Good")
        default: return qsTr("Excellent")
        }
    }
    function qualityColor(quality) {
        return quality <= 1 ? pal.error : quality === 2 ? pal.warning : pal.success
    }
    function rowSuffix(row) {
        let suffix = ""
        if (row.excluded)
            suffix += qsTr(" (Excluded)")
        if (row.expired)
            suffix += qsTr(" (Expired)")
        return suffix
    }

    component Caption: Text {
        textFormat: Text.PlainText
        font: theme.captionFont
        color: view.pal.cardTextSecondary
    }
    component FilterToggle: RowLayout {
        property alias checked: toggleControl.checked
        property alias label: toggleLabel.text
        property alias toggleObjectName: toggleControl.objectName
        signal toggled(bool on)
        spacing: 8
        Toggle {
            id: toggleControl
            pal: view.pal
            text: toggleLabel.text
            onClicked: parent.toggled(checked)
        }
        Text { textFormat: Text.PlainText; id: toggleLabel; font: theme.bodyFont; color: view.pal.cardText }
    }
    component EmptyNote: Text {
        textFormat: Text.PlainText
        Layout.fillWidth: true
        Layout.topMargin: 24
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        font: theme.bodyFont
        color: view.pal.cardTextSecondary
    }

    // Row actions; `kind` and `row` address the entry in QuickReports
    Menu {
        id: rowMenu
        objectName: "modernQuickReportsMenu"
        property string kind
        property int row: -1
        property bool excludedState: false
        function openFor(kind, row) {
            rowMenu.kind = kind
            rowMenu.row = row
            rowMenu.excludedState = view.reports.excluded(kind, row)
            rowMenu.popup()
        }
        MenuItem { text: qsTr("Edit Entry…"); onTriggered: view.reports.edit(rowMenu.kind, rowMenu.row) }
        MenuItem {
            text: rowMenu.excludedState ? qsTr("Include in reports") : qsTr("Exclude from reports")
            height: rowMenu.kind === "passkeys" ? 0 : implicitHeight
            visible: rowMenu.kind !== "passkeys"
            onTriggered: view.reports.setExcluded(rowMenu.kind, rowMenu.row, !rowMenu.excludedState)
        }
        MenuItem {
            text: qsTr("Export Passkey…")
            height: rowMenu.kind === "passkeys" ? implicitHeight : 0
            visible: rowMenu.kind === "passkeys"
            onTriggered: view.reports.exportPasskey(rowMenu.row)
        }
        MenuItem {
            text: qsTr("Remove Browser Integration Data…")
            height: rowMenu.kind === "browser" ? implicitHeight : 0
            visible: rowMenu.kind === "browser"
            onTriggered: view.reports.removePluginData(rowMenu.row)
        }
        MenuSeparator {}
        MenuItem { text: qsTr("Expire Entry"); onTriggered: view.reports.expire(rowMenu.kind, rowMenu.row) }
        MenuItem { text: qsTr("Delete Entry…"); onTriggered: view.reports.remove(rowMenu.kind, rowMenu.row) }
    }

    // ---- Top bar
    Rectangle {
        id: topBar
        anchors.left: parent.left
        anchors.right: parent.right
        height: 56
        color: view.pal.background
        z: 2
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 20
            anchors.rightMargin: 16
            spacing: 12
            ModernIcon { name: "activity"; size: 18; color: view.pal.accent }
            Text {
                textFormat: Text.PlainText
                text: qsTr("Database Reports")
                font: theme.titleFont
                color: view.pal.textPrimary
            }
            Item { Layout.fillWidth: true }
            TextButton {
                objectName: "modernQuickReportsRefresh"
                text: qsTr("Refresh")
                iconName: "refresh"
                pal: view.pal
                onClicked: view.reports.refresh()
            }
            TextButton {
                objectName: "modernQuickReportsClose"
                text: qsTr("Done")
                primary: true
                pal: view.pal
                onClicked: kpxc.closePage()
            }
        }
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: view.pal.border }
    }

    Flickable {
        id: flick
        objectName: "modernQuickReportsFlick"
        anchors.top: topBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        contentHeight: content.implicitHeight + 40
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

        ColumnLayout {
            id: content
            x: Math.max(20, (flick.width - width) / 2)
            y: 20
            width: Math.min(flick.width - 40, 860)
            spacing: 14

            Segmented {
                id: tabs
                objectName: "modernQuickReportsTabs"
                Layout.fillWidth: true
                pal: view.pal
                value: view.tab
                options: {
                    const list = [{ value: "health", label: qsTr("Health Check") },
                                  { value: "statistics", label: qsTr("Statistics") }]
                    if (view.reports.passkeysAvailable)
                        list.push({ value: "passkeys", label: qsTr("Passkeys") })
                    if (view.reports.browserAvailable)
                        list.push({ value: "browser", label: qsTr("Browser Statistics") })
                    return list
                }
                onActivated: (v) => view.tab = v
            }

            // ---- Filters
            Flow {
                Layout.fillWidth: true
                spacing: 20
                visible: view.tab !== "statistics"
                FilterToggle {
                    toggleObjectName: "modernQuickReportsShowExcluded"
                    visible: view.tab === "health" && view.reports.anyExcluded
                    label: qsTr("Also show entries that have been excluded from reports")
                    checked: view.reports.showExcluded
                    onToggled: (on) => view.reports.showExcluded = on
                }
                FilterToggle {
                    toggleObjectName: "modernQuickReportsShowExpired"
                    label: qsTr("Show expired entries")
                    checked: view.reports.showExpired
                    onToggled: (on) => view.reports.showExpired = on
                }
                FilterToggle {
                    visible: view.tab === "browser"
                    label: qsTr("Only show entries that have a URL")
                    checked: view.reports.browserUrlsOnly
                    onToggled: (on) => view.reports.browserUrlsOnly = on
                }
                FilterToggle {
                    visible: view.tab === "browser"
                    label: qsTr("Only show entries that have Browser Integration settings")
                    checked: view.reports.browserSettingsOnly
                    onToggled: (on) => view.reports.browserSettingsOnly = on
                }
            }
            RowLayout {
                Layout.fillWidth: true
                visible: view.tab === "passkeys"
                Caption {
                    Layout.fillWidth: true
                    text: qsTr("Right-click a passkey to export it.")
                    wrapMode: Text.WordWrap
                }
                TextButton {
                    objectName: "modernQuickReportsImportPasskey"
                    text: qsTr("Import Passkey…")
                    iconName: "key"
                    pal: view.pal
                    onClicked: view.reports.importPasskey()
                }
            }

            // ---- Health check
            EmptyNote {
                objectName: "modernQuickReportsHealthy"
                visible: view.tab === "health" && view.reports.health.length === 0
                text: qsTr("Congratulations, everything is healthy!")
            }
            Repeater {
                id: healthRows
                objectName: "modernQuickReportsHealthRows"
                model: view.tab === "health" ? view.reports.health : []
                delegate: EntryCard {
                    required property var modelData
                    required property int index
                    kind: "health"
                    rowIndex: index
                    title: modelData.title + view.rowSuffix(modelData)
                    path: modelData.path
                    avatar: modelData.avatar
                    detail: modelData.reason
                    badge: view.qualityLabel(modelData.quality) + " · " + modelData.score
                    badgeColor: view.qualityColor(modelData.quality)
                }
            }

            // ---- Statistics
            Rectangle {
                objectName: "modernQuickReportsStatistics"
                visible: view.tab === "statistics"
                Layout.fillWidth: true
                radius: theme.radiusLg + 2
                color: view.pal.surface
                border.width: 1
                border.color: view.pal.border
                implicitHeight: statsColumn.implicitHeight + 16
                Column {
                    id: statsColumn
                    x: 0
                    y: 8
                    width: parent.width
                    Repeater {
                        model: view.reports.statistics
                        delegate: Item {
                            required property var modelData
                            required property int index
                            width: statsColumn.width
                            height: statRow.implicitHeight + 16
                            Rectangle {
                                visible: index > 0
                                x: 16
                                width: parent.width - 32
                                height: 1
                                color: view.pal.border
                            }
                            RowLayout {
                                id: statRow
                                x: 16
                                width: parent.width - 32
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: 12
                                Text {
                                    textFormat: Text.PlainText
                                    Layout.preferredWidth: parent.width * 0.4
                                    Layout.alignment: Qt.AlignTop
                                    text: modelData.name
                                    font: theme.bodyFont
                                    color: view.pal.cardTextSecondary
                                    wrapMode: Text.WordWrap
                                }
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    RowLayout {
                                        spacing: 6
                                        Rectangle {
                                            visible: modelData.bad
                                            width: 8
                                            height: 8
                                            radius: 4
                                            color: view.pal.error
                                        }
                                        Text {
                                            textFormat: Text.PlainText
                                            Layout.fillWidth: true
                                            text: modelData.value.length > 0 ? modelData.value : "–"
                                            font: theme.bodyStrongFont
                                            color: modelData.bad ? view.pal.error : view.pal.cardText
                                            wrapMode: Text.WrapAnywhere
                                        }
                                    }
                                    Caption {
                                        Layout.fillWidth: true
                                        visible: modelData.message.length > 0
                                        text: modelData.message
                                        wrapMode: Text.WordWrap
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // ---- Passkeys
            EmptyNote {
                visible: view.tab === "passkeys" && view.reports.passkeys.length === 0
                text: qsTr("No entries with passkeys.")
            }
            Repeater {
                objectName: "modernQuickReportsPasskeyRows"
                model: view.tab === "passkeys" ? view.reports.passkeys : []
                delegate: EntryCard {
                    required property var modelData
                    required property int index
                    kind: "passkeys"
                    rowIndex: index
                    title: modelData.title + view.rowSuffix(modelData)
                    path: modelData.path
                    avatar: modelData.avatar
                    detail: [modelData.relyingParty, modelData.username].filter((s) => s.length > 0).join(" · ")
                    badge: modelData.urls.length > 0 ? modelData.urls[0] : ""
                    badgeColor: view.pal.cardTextSecondary
                }
            }

            // ---- Browser statistics
            EmptyNote {
                visible: view.tab === "browser" && view.reports.browser.length === 0
                text: qsTr("No entries with a URL, or none has browser extension settings saved.")
            }
            Repeater {
                objectName: "modernQuickReportsBrowserRows"
                model: view.tab === "browser" ? view.reports.browser : []
                delegate: EntryCard {
                    required property var modelData
                    required property int index
                    kind: "browser"
                    rowIndex: index
                    title: modelData.title + view.rowSuffix(modelData)
                    path: modelData.path
                    avatar: modelData.avatar
                    detail: {
                        const parts = []
                        if (modelData.urls.length > 0)
                            parts.push(modelData.urls.join(", "))
                        if (modelData.allowed.length > 0)
                            parts.push(qsTr("Allowed: %1").arg(modelData.allowed.join(", ")))
                        if (modelData.denied.length > 0)
                            parts.push(qsTr("Denied: %1").arg(modelData.denied.join(", ")))
                        return parts.join("\n")
                    }
                    badge: modelData.hasSettings ? qsTr("Browser settings") : ""
                    badgeColor: view.pal.accent
                }
            }
        }
    }

    // One entry of a report list: avatar, title, path, detail line(s) and a badge; click for actions
    component EntryCard: AbstractButton {
        id: card
        property string kind
        property int rowIndex
        property string path
        property string avatar
        property string detail
        property string badge
        property color badgeColor
        property alias title: titleText.text
        Layout.fillWidth: true
        implicitHeight: cardRow.implicitHeight + 20
        hoverEnabled: true
        focusPolicy: Qt.TabFocus
        Accessible.name: titleText.text
        Accessible.description: detail
        Accessible.role: Accessible.Button
        onClicked: rowMenu.openFor(kind, rowIndex)
        onDoubleClicked: view.reports.edit(kind, rowIndex)
        background: Rectangle {
            radius: theme.radiusLg
            color: card.hovered ? view.pal.surfaceHover : view.pal.surface
            border.width: card.visualFocus ? 2 : 1
            border.color: card.visualFocus ? view.pal.focusRing : view.pal.border
        }
        contentItem: Item {
            RowLayout {
                id: cardRow
                x: 14
                width: parent.width - 28
                anchors.verticalCenter: parent.verticalCenter
                spacing: 12
                Image {
                    Layout.preferredWidth: theme.avatarSize
                    Layout.preferredHeight: theme.avatarSize
                    Layout.alignment: Qt.AlignTop
                    sourceSize: Qt.size(theme.avatarSize * Screen.devicePixelRatio,
                                        theme.avatarSize * Screen.devicePixelRatio)
                    source: card.avatar ? "image://modern/" + card.avatar + "/" + theme.revision : ""
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Text {
                        textFormat: Text.PlainText
                        id: titleText
                        Layout.fillWidth: true
                        font: theme.bodyStrongFont
                        color: view.pal.cardText
                        elide: Text.ElideRight
                    }
                    Caption { Layout.fillWidth: true; text: card.path; elide: Text.ElideMiddle }
                    Text {
                        textFormat: Text.PlainText
                        Layout.fillWidth: true
                        visible: card.detail.length > 0
                        text: card.detail
                        font: theme.captionFont
                        color: view.pal.cardText
                        wrapMode: Text.WordWrap
                        maximumLineCount: 4
                        elide: Text.ElideRight
                    }
                }
                Rectangle {
                    visible: card.badge.length > 0
                    Layout.alignment: Qt.AlignTop
                    Layout.maximumWidth: 220
                    implicitWidth: badgeText.implicitWidth + 16
                    implicitHeight: badgeText.implicitHeight + 6
                    radius: height / 2
                    color: "transparent"
                    border.width: 1
                    border.color: card.badgeColor
                    Text {
                        textFormat: Text.PlainText
                        id: badgeText
                        anchors.centerIn: parent
                        width: Math.min(implicitWidth, 204)
                        text: card.badge
                        font: theme.captionFont
                        color: card.badgeColor
                        elide: Text.ElideRight
                    }
                }
            }
        }
    }
}
