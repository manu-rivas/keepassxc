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
        textFormat: Text.PlainText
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
    ParallelAnimation {
        id: fadeIn
        NumberAnimation { target: flick; property: "opacity"; from: 0.35; to: 1; duration: 180; easing.type: Easing.OutCubic }
        NumberAnimation { target: content; property: "y"; from: 14; to: 8; duration: 180; easing.type: Easing.OutCubic }
    }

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

    // Actions on the selected entry
    Item {
        id: toolbar
        objectName: "modernQuickDetailsBar"
        anchors.left: parent.left
        anchors.right: parent.right
        height: 52
        visible: flick.visible
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 24
            anchors.rightMargin: 14
            spacing: 4
            TextButton {
                objectName: "modernQuickEdit"
                iconName: "pencil"
                text: qsTr("Edit")
                pal: panel.pal
                onClicked: kpxc.editEntry(-1)
            }
            Item { Layout.fillWidth: true }
            IconButton {
                objectName: "modernQuickFavorite"
                implicitWidth: 32
                implicitHeight: 32
                iconSize: 17
                iconName: kpxc.entryFavorite ? "star-filled" : "star"
                // A gold of its own: the same star on every theme
                tint: kpxc.entryFavorite ? "#e8a600" : null
                text: kpxc.entryFavorite ? qsTr("Remove from favorites") : qsTr("Add to favorites")
                pal: panel.pal
                Accessible.checkable: true
                Accessible.checked: kpxc.entryFavorite
                onClicked: kpxc.toggleFavorite()
            }
            IconButton {
                id: moreButton
                objectName: "modernQuickEntryMenu"
                implicitWidth: 32
                implicitHeight: 32
                iconSize: 17
                iconName: "more"
                text: qsTr("More actions")
                pal: panel.pal
                // The entry's context menu (copy, auto-type, clone, move, delete...)
                onClicked: kpxc.showEntryContextMenu(kpxc.currentRow, moreButton.mapToItem(null, 0, moreButton.height + 2))
            }
        }
        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 1
            color: panel.pal.border
            opacity: flick.contentY > 2 ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: 120 } }
        }
    }

    Flickable {
        id: flick
        anchors.fill: parent
        anchors.topMargin: toolbar.height
        visible: kpxc.hasEntry && !editorLoader.active && !groupEditorLoader.active
        contentHeight: content.implicitHeight + 32
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
        ScrollFade { flickable: flick; color: panel.pal.background }

        ColumnLayout {
            id: content
            x: 24
            y: 8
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
                        textFormat: Text.PlainText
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
                        Text { textFormat: Text.PlainText; text: kpxc.entryGroup; font: theme.captionFont; color: panel.pal.textSecondary }
                    }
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
                    textFormat: Text.PlainText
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
                    interactive: true
                    onActivated: kpxc.copyUsername()
                    ValueText { text: kpxc.entryUsername }
                    actions: [
                        IconButton { iconName: "copy"; text: qsTr("Copy username"); pal: panel.pal; onClicked: kpxc.copyUsername() }
                    ]
                }
                DetailField {
                    label: qsTr("Password")
                    visible: kpxc.entryHasPassword
                    // Not a click-to-copy row: a secret reaches the clipboard only through its copy button
                    SecretText {
                        id: password
                        objectName: "modernQuickPassword"
                        // A password left shown is masked again after a while
                        Timer { interval: 60000; running: password.revealed; onTriggered: password.revealed = false }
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
                    interactive: true
                    onActivated: kpxc.copyUrl()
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
                        spacing: 10
                        width: parent.width
                        // The code is the thing to read here: larger digits, then the time left
                        SecretText {
                            objectName: "modernQuickTotp"
                            width: 132
                            anchors.verticalCenter: parent.verticalCenter
                            bridge: kpxc
                            kind: SecretText.Totp
                            revealed: kpxc.totpVisible
                            font.family: theme.monoFont.family
                            font.pixelSize: 20
                            font.weight: Font.DemiBold
                            font.letterSpacing: 1
                            color: totpRing.remaining <= 5 ? panel.pal.warning : panel.pal.cardText
                            Behavior on color { ColorAnimation { duration: 200 } }
                        }
                        TotpRing {
                            id: totpRing
                            anchors.verticalCenter: parent.verticalCenter
                            width: 18
                            height: 18
                            period: kpxc.totpPeriod
                            pal: panel.pal
                        }
                        Text {
                            textFormat: Text.PlainText
                            anchors.verticalCenter: parent.verticalCenter
                            text: qsTr("%1 s").arg(Math.ceil(totpRing.remaining))
                            font: theme.captionFont
                            color: totpRing.remaining <= 5 ? panel.pal.warning : panel.pal.textTertiary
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
                    delegate: TagChip {
                        required property string modelData
                        text: modelData
                        pal: panel.pal
                        small: true
                    }
                }
            }

            // Metadata: small labelled facts instead of one run-on line
            Flow {
                Layout.fillWidth: true
                Layout.topMargin: 2
                spacing: 16
                component Fact: Row {
                    property string iconName
                    property alias text: factText.text
                    property color ink: panel.pal.textTertiary
                    spacing: 5
                    ModernIcon { anchors.verticalCenter: parent.verticalCenter; name: parent.iconName; size: 12; color: parent.ink }
                    Text {
                        id: factText
                        textFormat: Text.PlainText
                        anchors.verticalCenter: parent.verticalCenter
                        font: theme.captionFont
                        color: parent.ink
                    }
                }
                Fact { iconName: "clock"; text: qsTr("Modified %1").arg(kpxc.entryModified) }
                Fact {
                    visible: kpxc.entryExpiry.length > 0 && !kpxc.entryExpired
                    iconName: "calendar"
                    text: qsTr("Expires %1").arg(kpxc.entryExpiry)
                }
                Fact {
                    visible: kpxc.entryAttachmentCount > 0
                    iconName: "paperclip"
                    text: qsTr("%n attachment(s)", "", kpxc.entryAttachmentCount)
                }
            }
        }
    }
}
