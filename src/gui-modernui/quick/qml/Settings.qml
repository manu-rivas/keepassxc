// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickSettings for the contract.

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Application settings page: the common General and Security settings, built from QuickSettings.sections
Rectangle {
    id: view
    objectName: "modernQuickSettings"
    required property var settings
    readonly property var pal: theme.details
    // Edited values by id (items and their numbers); starts from the stored values
    property var values: ({})
    color: pal.background

    function load() {
        const next = {}
        for (const section of view.settings.sections) {
            for (const item of section.items) {
                next[item.id] = item.value
                if (item.number)
                    next[item.number.id] = item.number.value
            }
        }
        view.values = next
    }
    function setValue(id, value) {
        const next = Object.assign({}, view.values)
        next[id] = value
        view.values = next
    }
    function save() { return view.settings.save(view.values) }

    Component.onCompleted: { load(); forceActiveFocus() }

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
                objectName: "modernQuickSettingsCancel"
                text: qsTr("Cancel")
                pal: view.pal
                onClicked: kpxc.closePage()
            }
            Text {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                text: qsTr("Settings")
                font: theme.bodyStrongFont
                color: view.pal.textSecondary
                elide: Text.ElideRight
            }
            TextButton {
                objectName: "modernQuickSettingsSave"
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
        objectName: "modernQuickSettingsFlick"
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

            Repeater {
                model: view.settings.sections
                delegate: Rectangle {
                    id: card
                    required property var modelData
                    Layout.fillWidth: true
                    radius: theme.radiusLg + 2
                    color: view.pal.surface
                    border.width: 1
                    border.color: view.pal.border
                    implicitHeight: cardColumn.implicitHeight + 28
                    ColumnLayout {
                        id: cardColumn
                        x: 16
                        y: 14
                        width: parent.width - 32
                        spacing: 12
                        RowLayout {
                            spacing: 10
                            ModernIcon { name: card.modelData.icon; size: 16; color: view.pal.accent }
                            Text { text: card.modelData.title; font: theme.bodyStrongFont; color: view.pal.cardText }
                        }
                        Repeater {
                            model: card.modelData.items
                            delegate: RowLayout {
                                id: row
                                required property var modelData
                                readonly property bool active: modelData.enabled
                                    && !(modelData.disabledBy && view.values[modelData.disabledBy] === true)
                                Layout.fillWidth: true
                                spacing: 12
                                opacity: active ? 1 : 0.5
                                Text {
                                    Layout.fillWidth: true
                                    text: row.modelData.label
                                    font: theme.bodyFont
                                    color: view.pal.cardText
                                    wrapMode: Text.WordWrap
                                }
                                Text {
                                    visible: row.modelData.managed
                                    text: qsTr("Managed")
                                    font: theme.captionFont
                                    color: view.pal.cardTextSecondary
                                }
                                NumberBox {
                                    objectName: row.modelData.number ? "modernQuickSettings_" + row.modelData.number.id : ""
                                    visible: !!row.modelData.number
                                    enabled: row.active && view.values[row.modelData.id] === true
                                             && !(row.modelData.number && row.modelData.number.managed)
                                    opacity: enabled ? 1 : 0.5
                                    implicitWidth: 80
                                    pal: view.pal
                                    label: row.modelData.label
                                    from: row.modelData.number ? row.modelData.number.from : 0
                                    to: row.modelData.number ? row.modelData.number.to : 0
                                    value: row.modelData.number ? view.values[row.modelData.number.id] ?? 0 : 0
                                    onEdited: view.setValue(row.modelData.number.id, value)
                                }
                                Text {
                                    visible: !!row.modelData.number
                                    text: row.modelData.number ? row.modelData.number.suffix.trim() : ""
                                    font: theme.captionFont
                                    color: view.pal.cardTextSecondary
                                }
                                Dropdown {
                                    objectName: row.modelData.type === "choice" ? "modernQuickSettings_" + row.modelData.id : ""
                                    visible: row.modelData.type === "choice"
                                    enabled: row.active
                                    implicitWidth: 200
                                    pal: view.pal
                                    textRole: "label"
                                    valueRole: "value"
                                    model: row.modelData.type === "choice" ? row.modelData.options : []
                                    currentIndex: row.modelData.type === "choice"
                                                  ? Math.max(0, indexOfValue(view.values[row.modelData.id])) : -1
                                    onActivated: view.setValue(row.modelData.id, currentValue)
                                }
                                Toggle {
                                    objectName: "modernQuickSettings_" + row.modelData.id
                                    visible: row.modelData.type === "bool"
                                    enabled: row.active
                                    pal: view.pal
                                    text: row.modelData.label
                                    checked: view.values[row.modelData.id] === true
                                    onClicked: view.setValue(row.modelData.id, checked)
                                }
                            }
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                radius: theme.radiusLg + 2
                color: view.pal.surface
                border.width: 1
                border.color: view.pal.border
                implicitHeight: moreColumn.implicitHeight + 28
                ColumnLayout {
                    id: moreColumn
                    x: 16
                    y: 14
                    width: parent.width - 32
                    spacing: 10
                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Language, toolbar, Browser Integration, SSH Agent, KeeShare and the remaining "
                                   + "options are in the standard settings. Unsaved changes on this page are discarded.")
                        font: theme.captionFont
                        color: view.pal.cardTextSecondary
                        wrapMode: Text.WordWrap
                    }
                    TextButton {
                        objectName: "modernQuickSettingsStandard"
                        text: qsTr("All settings…")
                        iconName: "sliders"
                        pal: view.pal
                        onClicked: view.settings.openStandard()
                    }
                }
            }
        }
    }
}
