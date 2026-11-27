// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickBridge for the contract.

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import org.keepassxc.modern

Rectangle {
    id: panel
    objectName: "modernQuickDetails"
    readonly property var pal: theme.details
    color: pal.background

    component Card: Rectangle {
        Layout.fillWidth: true
        radius: theme.radiusLg
        color: panel.pal.surface
        border.width: 1
        border.color: panel.pal.border
        implicitHeight: cardColumn.implicitHeight
        default property alias fields: cardColumn.data
        ColumnLayout {
            id: cardColumn
            anchors.left: parent.left
            anchors.right: parent.right
            spacing: 0
        }
    }

    component ValueText: Text {
        width: parent ? parent.width : implicitWidth
        font: theme.bodyFont
        color: panel.pal.cardText
        elide: Text.ElideRight
    }

    EmptyState {
        anchors.fill: parent
        visible: !kpxc.hasEntry && !editorLoader.active && !groupEditorLoader.active
        pal: panel.pal
        iconName: "key"
        title: qsTr("No entry selected")
        message: qsTr("Select an entry to see its details.")
    }

    // A short fade when another entry is shown
    property int shownRow: -1
    Connections {
        target: kpxc
        function onCurrentChanged() {
            if (kpxc.currentRow !== panel.shownRow) {
                panel.shownRow = kpxc.currentRow
                fadeIn.restart()
            }
        }
        function onEditorChanged() {
            if (kpxc.editor) {
                editorLoader.session = kpxc.editor
                editorLoader.active = true
            } else {
                // Destroy the editor (and the inputs holding secrets) before dropping the session
                editorLoader.active = false
                editorLoader.session = null
            }
        }
        function onGroupEditorChanged() {
            if (kpxc.groupEditor) {
                groupEditorLoader.session = kpxc.groupEditor
                groupEditorLoader.active = true
            } else {
                groupEditorLoader.active = false
                groupEditorLoader.session = null
            }
        }
    }
    // Restoring a history item reloads the editor with that version's values
    Connections {
        target: editorLoader.session
        ignoreUnknownSignals: true
        function onLoaded() {
            if (editorLoader.active) {
                editorLoader.active = false
                editorLoader.active = true
            }
        }
    }
    NumberAnimation { id: fadeIn; target: flick; property: "opacity"; from: 0.35; to: 1; duration: 160; easing.type: Easing.OutCubic }

    Loader {
        id: editorLoader
        objectName: "modernQuickEditorLoader"
        property var session: null
        anchors.fill: parent
        z: 5
        active: false
        sourceComponent: Component {
            EntryEditor { editor: editorLoader.session }
        }
    }

    Loader {
        id: groupEditorLoader
        objectName: "modernQuickGroupEditorLoader"
        property var session: null
        anchors.fill: parent
        z: 5
        active: false
        sourceComponent: Component {
            GroupEditor { editor: groupEditorLoader.session }
        }
    }

    Flickable {
        id: flick
        anchors.fill: parent
        visible: kpxc.hasEntry && !editorLoader.active && !groupEditorLoader.active
        contentHeight: content.implicitHeight + 48
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

        ColumnLayout {
            id: content
            x: 24
            y: 24
            width: Math.min(flick.width - 48, 720)
            spacing: 16

            // Header: avatar, title, group, edit
            RowLayout {
                Layout.fillWidth: true
                spacing: 14
                Image {
                    Layout.preferredWidth: 48
                    Layout.preferredHeight: 48
                    sourceSize: Qt.size(48 * Screen.devicePixelRatio, 48 * Screen.devicePixelRatio)
                    source: kpxc.entryAvatar ? "image://modern/" + kpxc.entryAvatar + "/" + theme.revision : ""
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Text {
                        objectName: "modernQuickEntryTitle"
                        Layout.fillWidth: true
                        text: kpxc.entryTitle
                        font: theme.headlineFont
                        color: panel.pal.textPrimary
                        elide: Text.ElideRight
                    }
                    Row {
                        spacing: 5
                        ModernIcon { anchors.verticalCenter: parent.verticalCenter; name: "folder"; size: 12; color: panel.pal.textSecondary }
                        Text { text: kpxc.entryGroup; font: theme.captionFont; color: panel.pal.textSecondary }
                    }
                }
                TextButton {
                    objectName: "modernQuickEdit"
                    iconName: "pencil"
                    text: qsTr("Edit")
                    pal: panel.pal
                    onClicked: kpxc.editEntry(-1)
                }
            }

            // Expired warning
            Rectangle {
                Layout.fillWidth: true
                visible: kpxc.entryExpired
                radius: theme.radiusMd
                color: panel.pal.warningSurface
                implicitHeight: warningText.implicitHeight + 20
                Text {
                    id: warningText
                    anchors.verticalCenter: parent.verticalCenter
                    x: 14
                    width: parent.width - 28
                    text: qsTr("This entry expired on %1.").arg(kpxc.entryExpiry)
                    font: theme.bodyFont
                    color: panel.pal.textPrimary
                    wrapMode: Text.WordWrap
                }
            }

            // Credentials
            Card {
                DetailField {
                    label: qsTr("Username")
                    visible: kpxc.entryUsername.length > 0
                    ValueText { text: kpxc.entryUsername }
                    actions: [
                        IconButton { iconName: "copy"; text: qsTr("Copy username"); pal: panel.pal; onClicked: kpxc.copyUsername() }
                    ]
                }
                DetailField {
                    label: qsTr("Password")
                    visible: kpxc.entryHasPassword
                    SecretText {
                        id: password
                        objectName: "modernQuickPassword"
                        width: parent.width
                        bridge: kpxc
                        kind: SecretText.Password
                        font: theme.monoFont
                        color: panel.pal.cardText
                    }
                    actions: [
                        IconButton {
                            visible: kpxc.passwordRevealAllowed
                            iconName: password.revealed ? "eye-off" : "eye"
                            text: password.revealed ? qsTr("Hide password") : qsTr("Show password")
                            pal: panel.pal
                            onClicked: password.revealed = !password.revealed
                        },
                        IconButton { iconName: "copy"; text: qsTr("Copy password"); pal: panel.pal; onClicked: kpxc.copyPassword() }
                    ]
                }
                DetailField {
                    label: qsTr("Website")
                    visible: kpxc.entryUrl.length > 0
                    ValueText { text: kpxc.entryUrl; color: panel.pal.accent }
                    actions: [
                        IconButton { iconName: "external"; text: qsTr("Open URL"); pal: panel.pal; onClicked: kpxc.openUrl() },
                        IconButton { iconName: "copy"; text: qsTr("Copy URL"); pal: panel.pal; onClicked: kpxc.copyUrl() }
                    ]
                }
                DetailField {
                    label: qsTr("One-time password")
                    visible: kpxc.entryHasTotp
                    divider: false
                    Row {
                        spacing: 8
                        width: parent.width
                        SecretText {
                            objectName: "modernQuickTotp"
                            width: 110
                            anchors.verticalCenter: parent.verticalCenter
                            bridge: kpxc
                            kind: SecretText.Totp
                            revealed: kpxc.totpVisible
                            font: theme.monoFont
                            color: panel.pal.cardText
                        }
                        TotpRing {
                            anchors.verticalCenter: parent.verticalCenter
                            period: kpxc.totpPeriod
                            pal: panel.pal
                        }
                    }
                    actions: [
                        IconButton { iconName: "copy"; text: qsTr("Copy one-time password"); pal: panel.pal; onClicked: kpxc.copyTotp() }
                    ]
                }
            }

            // Notes
            Card {
                visible: kpxc.entryNotes.length > 0
                DetailField {
                    label: qsTr("Notes")
                    divider: false
                    Text {
                        width: parent.width
                        text: kpxc.entryNotes
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        font: theme.bodyFont
                        color: panel.pal.cardText
                    }
                }
            }

            // Tags
            Flow {
                Layout.fillWidth: true
                visible: kpxc.entryTags.length > 0
                spacing: 6
                Repeater {
                    model: kpxc.entryTags
                    delegate: Rectangle {
                        required property string modelData
                        radius: height / 2
                        implicitHeight: 22
                        implicitWidth: tagText.implicitWidth + 18
                        color: Qt.rgba(panel.pal.accent.r, panel.pal.accent.g, panel.pal.accent.b, panel.pal.dark ? 0.18 : 0.10)
                        Text {
                            id: tagText
                            anchors.centerIn: parent
                            text: modelData
                            font: theme.captionFont
                            color: panel.pal.accent
                        }
                    }
                }
            }

            // Metadata
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                font: theme.captionFont
                color: panel.pal.textTertiary
                text: {
                    const parts = [qsTr("Modified %1").arg(kpxc.entryModified)]
                    if (kpxc.entryExpiry.length > 0 && !kpxc.entryExpired)
                        parts.push(qsTr("Expires %1").arg(kpxc.entryExpiry))
                    if (kpxc.entryAttachmentCount > 0)
                        parts.push(qsTr("%n attachment(s)", "", kpxc.entryAttachmentCount))
                    return parts.join("  ·  ")
                }
            }
        }
    }
}
