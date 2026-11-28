// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickDatabaseSettings for the contract.

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Database settings page: general settings, custom icon maintenance and, in the Security tab, credentials and
// encryption (DatabaseSecurity). Remote Sync, Browser Integration and KeeShare open the standard pages.
Rectangle {
    id: view
    objectName: "modernQuickDatabaseSettings"
    required property var settings
    readonly property var pal: theme.details
    property string publicColor: ""
    property int publicIcon: -1
    property var selectedIcons: ({})
    // "general" | "security"
    property string tab: "general"
    color: pal.background

    function form() {
        return {
            name: nameInput.text,
            description: descriptionInput.text,
            defaultUsername: usernameInput.text,
            publicName: publicNameInput.text,
            publicColor: view.publicColor,
            publicIcon: view.publicIcon,
            recycleBin: recycleBinToggle.checked,
            compression: compressionToggle.checked,
            historyMaxItemsEnabled: historyItemsToggle.checked,
            historyMaxItems: historyItemsBox.value,
            historyMaxSizeEnabled: historySizeToggle.checked,
            historyMaxSize: historySizeBox.value,
            autosaveEnabled: autosaveToggle.checked,
            autosaveDelay: autosaveBox.value,
            security: securityPage.form()
        }
    }
    function save() { return view.settings.save(form()) }
    function selectedIconList() {
        return Object.keys(view.selectedIcons).filter((k) => view.selectedIcons[k])
    }

    Component.onCompleted: {
        const v = view.settings.values
        nameInput.text = v.name
        descriptionInput.text = v.description
        usernameInput.text = v.defaultUsername
        publicNameInput.text = v.publicName
        view.publicColor = v.publicColor
        view.publicIcon = v.publicIcon
        recycleBinToggle.checked = v.recycleBin
        compressionToggle.checked = v.compression
        historyItemsToggle.checked = v.historyMaxItemsEnabled
        historyItemsBox.value = v.historyMaxItems
        historySizeToggle.checked = v.historyMaxSizeEnabled
        historySizeBox.value = v.historyMaxSize
        autosaveToggle.checked = v.autosaveEnabled
        autosaveBox.value = v.autosaveDelay
        nameInput.forceActiveFocus()
    }

    // Credentials or encryption were not saved: show them (the reason was shown in a message box)
    Connections {
        target: view.settings
        function onSecurityTab(which) {
            view.tab = "security"
            flick.contentY = 0
        }
    }

    Keys.onPressed: (event) => {
        if (event.key === Qt.Key_Escape) {
            kpxc.closePage()
            event.accepted = true
        } else if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter)
                   && (event.modifiers & Qt.ControlModifier)) {
            view.save()
            event.accepted = true
        }
    }

    component Card: Rectangle {
        id: card
        property string title
        property string iconName
        Layout.fillWidth: true
        radius: theme.radiusLg + 2
        color: view.pal.surface
        border.width: 1
        border.color: view.pal.border
        implicitHeight: cardColumn.implicitHeight + 28
        default property alias rows: cardColumn.data
        ColumnLayout {
            id: cardColumn
            x: 16
            y: 14
            width: parent.width - 32
            spacing: 12
            RowLayout {
                spacing: 10
                ModernIcon { name: card.iconName; size: 16; color: view.pal.accent }
                Text { textFormat: Text.PlainText; text: card.title; font: theme.bodyStrongFont; color: view.pal.cardText }
            }
        }
    }
    component Caption: Text {
        textFormat: Text.PlainText
        Layout.fillWidth: true
        font: theme.captionFont
        color: view.pal.cardTextSecondary
        wrapMode: Text.WordWrap
    }
    component Field: ColumnLayout {
        id: fieldRoot
        property string label
        default property alias field: fieldBox.data
        Layout.fillWidth: true
        spacing: 4
        Text { textFormat: Text.PlainText; text: fieldRoot.label; font: theme.captionFont; color: view.pal.cardTextSecondary }
        Rectangle {
            id: fieldBox
            Layout.fillWidth: true
            implicitHeight: 34
            radius: theme.radiusMd
            color: view.pal.background
            border.width: 1
            border.color: view.pal.border
        }
    }
    component SwitchRow: RowLayout {
        property alias checked: switchControl.checked
        property alias text: switchLabel.text
        property alias switchObjectName: switchControl.objectName
        default property alias extra: extraRow.data
        Layout.fillWidth: true
        spacing: 12
        Text { textFormat: Text.PlainText; id: switchLabel; Layout.fillWidth: true; font: theme.bodyFont; color: view.pal.cardText; wrapMode: Text.WordWrap }
        RowLayout { id: extraRow; spacing: 8 }
        Toggle { id: switchControl; pal: view.pal; text: switchLabel.text }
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
            anchors.leftMargin: 16
            anchors.rightMargin: 16
            spacing: 8
            TextButton {
                objectName: "modernQuickDatabaseSettingsCancel"
                text: qsTr("Cancel")
                pal: view.pal
                onClicked: kpxc.closePage()
            }
            Text {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                text: qsTr("Database Settings")
                font: theme.bodyStrongFont
                color: view.pal.textSecondary
                elide: Text.ElideRight
            }
            TextButton {
                objectName: "modernQuickDatabaseSettingsSave"
                text: qsTr("Save")
                iconName: "check"
                primary: true
                pal: view.pal
                onClicked: view.save()
            }
        }
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: view.pal.border }
    }

    Flickable {
        id: flick
        objectName: "modernQuickDatabaseSettingsFlick"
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
            width: Math.min(flick.width - 40, 680)
            spacing: 14

            Caption {
                text: view.settings.filePath
                elide: Text.ElideMiddle
                wrapMode: Text.NoWrap
            }

            Segmented {
                objectName: "modernQuickDatabaseSettingsTabs"
                Layout.alignment: Qt.AlignHCenter
                pal: view.pal
                options: [{ value: "general", label: qsTr("General") },
                          { value: "security", label: view.settings.security.texts.security }]
                value: view.tab
                onActivated: (v) => { view.tab = v; flick.contentY = 0 }
            }

            DatabaseSecurity {
                id: securityPage
                objectName: "modernQuickDatabaseSecurity"
                visible: view.tab === "security"
                Layout.fillWidth: true
                security: view.settings.security
                pal: view.pal
            }

            Card {
                visible: view.tab === "general"
                title: qsTr("General")
                iconName: "note"
                Field {
                    label: qsTr("Database name")
                    PlainInput {
                        id: nameInput
                        objectName: "modernQuickDatabaseSettingsName"
                        anchors.fill: parent
                        anchors.leftMargin: 10
                        anchors.rightMargin: 10
                        pal: view.pal
                    }
                }
                Field {
                    label: qsTr("Description")
                    PlainInput {
                        id: descriptionInput
                        objectName: "modernQuickDatabaseSettingsDescription"
                        anchors.fill: parent
                        anchors.leftMargin: 10
                        anchors.rightMargin: 10
                        pal: view.pal
                    }
                }
                Field {
                    label: qsTr("Default username")
                    PlainInput {
                        id: usernameInput
                        objectName: "modernQuickDatabaseSettingsUsername"
                        anchors.fill: parent
                        anchors.leftMargin: 10
                        anchors.rightMargin: 10
                        pal: view.pal
                    }
                }
            }

            Card {
                visible: view.tab === "general"
                title: qsTr("Unlock screen")
                iconName: "lock"
                Caption { text: qsTr("Shown before the database is unlocked. Do not use sensitive information.") }
                Field {
                    label: qsTr("Public name")
                    PlainInput {
                        id: publicNameInput
                        objectName: "modernQuickDatabaseSettingsPublicName"
                        anchors.fill: parent
                        anchors.leftMargin: 10
                        anchors.rightMargin: 10
                        pal: view.pal
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    Text { textFormat: Text.PlainText; Layout.fillWidth: true; text: qsTr("Color"); font: theme.bodyFont; color: view.pal.cardText }
                    Rectangle {
                        objectName: "modernQuickDatabaseSettingsPublicColor"
                        width: 34
                        height: 24
                        radius: theme.radiusMd
                        color: view.publicColor.length > 0 ? view.publicColor : "transparent"
                        border.width: 1
                        border.color: view.pal.border
                        Text {
                            textFormat: Text.PlainText
                            anchors.centerIn: parent
                            visible: view.publicColor.length === 0
                            text: "–"
                            font: theme.captionFont
                            color: view.pal.cardTextSecondary
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: view.publicColor = view.settings.pickColor(view.publicColor)
                        }
                    }
                    TextButton {
                        visible: view.publicColor.length > 0
                        text: qsTr("Clear")
                        pal: view.pal
                        onClicked: view.publicColor = ""
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    Text { textFormat: Text.PlainText; Layout.fillWidth: true; text: qsTr("Icon"); font: theme.bodyFont; color: view.pal.cardText }
                    Image {
                        visible: view.publicIcon >= 0
                        Layout.preferredWidth: 24
                        Layout.preferredHeight: 24
                        sourceSize: Qt.size(24 * Screen.devicePixelRatio, 24 * Screen.devicePixelRatio)
                        source: view.publicIcon >= 0 ? view.settings.icons.builtinSource(view.publicIcon) : ""
                    }
                    TextButton {
                        objectName: "modernQuickDatabaseSettingsPublicIconPick"
                        text: iconPopup.opened ? qsTr("Close") : qsTr("Choose…")
                        pal: view.pal
                        onClicked: iconPopup.opened ? iconPopup.close() : iconPopup.open()
                    }
                    TextButton {
                        visible: view.publicIcon >= 0
                        text: qsTr("Clear")
                        pal: view.pal
                        onClicked: view.publicIcon = -1
                    }
                }
                // Built-in icons only, as DatabaseSettingsWidgetGeneral::pickPublicIcon()
                Flow {
                    id: iconPopup
                    property bool opened: false
                    function open() { opened = true }
                    function close() { opened = false }
                    visible: opened
                    Layout.fillWidth: true
                    spacing: 4
                    Repeater {
                        model: iconPopup.opened ? view.settings.icons.builtinCount : 0
                        delegate: AbstractButton {
                            required property int index
                            width: 32
                            height: 32
                            hoverEnabled: true
                            Accessible.name: qsTr("Icon %1").arg(index)
                            background: Rectangle {
                                radius: theme.radiusMd
                                color: view.publicIcon === index ? view.pal.surfaceSelected
                                                                 : parent.hovered ? view.pal.surfaceHover : "transparent"
                            }
                            contentItem: Image {
                                fillMode: Image.PreserveAspectFit
                                sourceSize: Qt.size(20 * Screen.devicePixelRatio, 20 * Screen.devicePixelRatio)
                                source: view.settings.icons.builtinSource(index)
                            }
                            onClicked: { view.publicIcon = index; iconPopup.close() }
                        }
                    }
                }
            }

            Card {
                visible: view.tab === "general"
                title: qsTr("Storage")
                iconName: "save"
                SwitchRow {
                    id: recycleBinToggle
                    switchObjectName: "modernQuickDatabaseSettingsRecycleBin"
                    text: qsTr("Use recycle bin")
                }
                SwitchRow {
                    id: compressionToggle
                    switchObjectName: "modernQuickDatabaseSettingsCompression"
                    text: qsTr("Enable compression (recommended)")
                }
                SwitchRow {
                    id: autosaveToggle
                    switchObjectName: "modernQuickDatabaseSettingsAutosave"
                    text: qsTr("Autosave delay since last change (minutes)")
                    NumberBox {
                        id: autosaveBox
                        objectName: "modernQuickDatabaseSettingsAutosaveDelay"
                        enabled: autosaveToggle.checked
                        opacity: enabled ? 1 : 0.5
                        implicitWidth: 90
                        pal: view.pal
                        from: 0
                        to: 420000000
                    }
                }
            }

            Card {
                visible: view.tab === "general"
                title: qsTr("History")
                iconName: "history"
                SwitchRow {
                    id: historyItemsToggle
                    switchObjectName: "modernQuickDatabaseSettingsHistoryItems"
                    text: qsTr("Maximum history items per entry")
                    NumberBox {
                        id: historyItemsBox
                        objectName: "modernQuickDatabaseSettingsHistoryItemsValue"
                        enabled: historyItemsToggle.checked
                        opacity: enabled ? 1 : 0.5
                        implicitWidth: 90
                        pal: view.pal
                        from: 0
                        to: 2000000000
                    }
                }
                SwitchRow {
                    id: historySizeToggle
                    switchObjectName: "modernQuickDatabaseSettingsHistorySize"
                    text: qsTr("Maximum history size per entry (MiB)")
                    NumberBox {
                        id: historySizeBox
                        objectName: "modernQuickDatabaseSettingsHistorySizeValue"
                        enabled: historySizeToggle.checked
                        opacity: enabled ? 1 : 0.5
                        implicitWidth: 90
                        pal: view.pal
                        from: 1
                        to: 2047
                    }
                }
                Caption { text: qsTr("Older history items are removed when an entry is saved or these limits change.") }
            }

            Card {
                objectName: "modernQuickDatabaseSettingsIcons"
                visible: view.tab === "general"
                title: qsTr("Custom icons")
                iconName: "image"
                Caption {
                    text: view.settings.customIcons.length === 0
                          ? qsTr("This database has no custom icons.")
                          : qsTr("Select icons to delete them. Icons in use are replaced by the default icon.")
                }
                Flow {
                    Layout.fillWidth: true
                    spacing: 6
                    visible: view.settings.customIcons.length > 0
                    Repeater {
                        model: view.settings.customIcons
                        delegate: AbstractButton {
                            required property var modelData
                            readonly property bool selected: view.selectedIcons[modelData.uuid] === true
                            width: 40
                            height: 40
                            hoverEnabled: true
                            checkable: true
                            checked: selected
                            Accessible.name: modelData.uses > 0 ? qsTr("Custom icon, used %n time(s)", "", modelData.uses)
                                                                : qsTr("Custom icon, unused")
                            background: Rectangle {
                                radius: theme.radiusMd
                                color: parent.selected ? view.pal.surfaceSelected
                                                       : parent.hovered ? view.pal.surfaceHover : "transparent"
                                border.width: parent.selected ? 2 : 0
                                border.color: view.pal.accent
                            }
                            contentItem: Image {
                                fillMode: Image.PreserveAspectFit
                                sourceSize: Qt.size(24 * Screen.devicePixelRatio, 24 * Screen.devicePixelRatio)
                                source: modelData.source
                                opacity: modelData.uses > 0 ? 1 : 0.55
                            }
                            onClicked: {
                                const next = Object.assign({}, view.selectedIcons)
                                next[modelData.uuid] = !selected
                                view.selectedIcons = next
                            }
                        }
                    }
                }
                RowLayout {
                    visible: view.settings.customIcons.length > 0
                    spacing: 8
                    TextButton {
                        objectName: "modernQuickDatabaseSettingsDeleteIcons"
                        text: qsTr("Delete selected")
                        iconName: "trash"
                        enabled: view.selectedIconList().length > 0
                        opacity: enabled ? 1 : 0.5
                        pal: view.pal
                        onClicked: { view.settings.removeCustomIcons(view.selectedIconList()); view.selectedIcons = {} }
                    }
                    TextButton {
                        objectName: "modernQuickDatabaseSettingsPurgeIcons"
                        text: qsTr("Purge unused icons")
                        pal: view.pal
                        onClicked: { view.settings.purgeUnusedCustomIcons(); view.selectedIcons = {} }
                    }
                }
            }

            Card {
                visible: view.tab === "general"
                title: qsTr("Integrations")
                iconName: "globe"
                Caption {
                    text: qsTr("Remote Sync, Browser Integration and KeeShare open in the standard settings. "
                               + "Unsaved changes on this page are discarded.")
                }
                Flow {
                    Layout.fillWidth: true
                    spacing: 8
                    TextButton {
                        objectName: "modernQuickDatabaseSettingsRemote"
                        text: qsTr("Remote Sync…")
                        iconName: "globe"
                        pal: view.pal
                        onClicked: view.settings.openRemoteSync()
                    }
                    TextButton {
                        objectName: "modernQuickDatabaseSettingsStandard"
                        text: qsTr("All database settings…")
                        iconName: "sliders"
                        pal: view.pal
                        onClicked: view.settings.openStandard()
                    }
                }
            }
        }
    }
}
