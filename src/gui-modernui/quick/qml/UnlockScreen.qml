// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickUnlockScreen for the contract.

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Unlock screen: a centered card over the standard DatabaseOpenWidget, which does the unlocking. The password
// only lives in passwordInput (and in the hidden standard field); it is never a property of this page.
Rectangle {
    id: page
    objectName: "modernQuickUnlockRoot"
    readonly property var pal: theme.main
    readonly property var st: unlock ? unlock.state : ({})
    property bool capsLock: false
    color: pal.content

    function focusPassword() {
        if (!page.st.quickUnlock)
            passwordInput.forceActiveFocus()
        else
            quickButton.forceActiveFocus()
    }

    Component.onCompleted: unlock.setPasswordInput(passwordInput)
    Connections {
        target: unlock
        function onFocusPassword() {
            // The form was shown or cleared (after unlocking, on lock, by the hide timer): a password typed
            // next is masked again, as DatabaseOpenWidget::clearForms() does with setShowPassword(false)
            if (passwordInput.length === 0)
                passwordInput.shown = false
            Qt.callLater(page.focusPassword)
        }
    }

    Keys.onEscapePressed: unlock.escape()

    Rectangle {
        id: card
        anchors.centerIn: parent
        width: Math.min(440, parent.width - 48)
        height: column.implicitHeight + 64
        radius: theme.radiusLg + 4
        color: page.pal.surface
        border.width: page.st.color ? 3 : 1
        border.color: page.st.color ? page.st.color : page.pal.border
        enabled: !page.st.busy
        opacity: page.st.busy ? 0.7 : 1

        ColumnLayout {
            id: column
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 32
            spacing: 14

            // ---- Header
            Rectangle {
                Layout.alignment: Qt.AlignHCenter
                implicitWidth: 64
                implicitHeight: 64
                radius: 20
                color: Qt.rgba(page.pal.accent.r, page.pal.accent.g, page.pal.accent.b, page.pal.dark ? 0.22 : 0.12)
                Image {
                    anchors.centerIn: parent
                    visible: page.st.icon >= 0
                    width: 36
                    height: 36
                    sourceSize: Qt.size(72, 72)
                    source: page.st.icon >= 0 ? "image://modern/dbicon/" + page.st.icon : ""
                }
                ModernIcon {
                    anchors.centerIn: parent
                    visible: page.st.icon < 0
                    name: "lock"
                    size: 28
                    color: page.pal.accent
                }
            }
            Text {
                objectName: "modernQuickUnlockTitle"
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                textFormat: Text.PlainText
                text: page.st.title || ""
                font: theme.headlineFont
                color: page.pal.textPrimary
            }
            Text {
                Layout.fillWidth: true
                Layout.topMargin: -8
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideMiddle
                textFormat: Text.PlainText
                text: page.st.fileName || ""
                font: theme.captionFont
                color: page.pal.textSecondary
            }

            // ---- Message from the standard page (errors, "press Escape again", quick unlock failures)
            Rectangle {
                objectName: "modernQuickUnlockMessage"
                readonly property var msg: page.st.message
                readonly property color tone: !msg ? page.pal.accent
                                            : msg.type === "error" ? page.pal.error
                                            : msg.type === "warning" ? page.pal.warning
                                            : msg.type === "positive" ? page.pal.success : page.pal.accent
                visible: !!msg
                Layout.fillWidth: true
                implicitHeight: messageText.implicitHeight + 20
                radius: theme.radiusMd
                color: Qt.rgba(tone.r, tone.g, tone.b, page.pal.dark ? 0.18 : 0.10)
                border.width: 1
                border.color: Qt.rgba(tone.r, tone.g, tone.b, 0.45)
                Accessible.role: Accessible.AlertMessage
                Accessible.name: messageText.text
                Text {
                    id: messageText
                    anchors.left: parent.left
                    anchors.right: closeMessage.left
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.leftMargin: 12
                    anchors.rightMargin: 4
                    wrapMode: Text.WordWrap
                    textFormat: Text.PlainText
                    text: parent.msg ? parent.msg.text : ""
                    font: theme.bodyFont
                    color: page.pal.textPrimary
                }
                IconButton {
                    id: closeMessage
                    anchors.right: parent.right
                    anchors.rightMargin: 6
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "x"
                    text: qsTr("Close message")
                    pal: page.pal
                    onClicked: unlock.closeMessage()
                }
            }

            // ---- Quick unlock (Touch ID)
            ColumnLayout {
                visible: page.st.quickUnlock === true
                Layout.fillWidth: true
                spacing: 10
                TextButton {
                    id: quickButton
                    objectName: "modernQuickUnlockQuick"
                    Layout.fillWidth: true
                    implicitHeight: 44
                    primary: true
                    iconName: "fingerprint"
                    text: page.st.quickUnlockText || ""
                    pal: page.pal
                    onClicked: unlock.quickUnlock()
                    Keys.onReturnPressed: unlock.quickUnlock()
                    Keys.onEnterPressed: unlock.quickUnlock()
                }
                TextButton {
                    objectName: "modernQuickUnlockReset"
                    Layout.alignment: Qt.AlignHCenter
                    text: page.st.resetQuickUnlockText || ""
                    pal: page.pal
                    onClicked: unlock.resetQuickUnlock()
                }
            }

            // ---- Password and additional keys
            ColumnLayout {
                visible: page.st.quickUnlock !== true
                Layout.fillWidth: true
                spacing: 12

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 46
                    radius: theme.radiusMd
                    color: page.pal.content
                    border.width: passwordInput.activeFocus ? 2 : 1
                    border.color: passwordInput.activeFocus ? page.pal.focusRing : page.pal.border
                    ModernIcon {
                        x: 14
                        anchors.verticalCenter: parent.verticalCenter
                        name: "key"
                        size: 16
                        color: passwordInput.activeFocus ? page.pal.accent : page.pal.textSecondary
                    }
                    PlainInput {
                        id: passwordInput
                        objectName: "modernQuickUnlockPassword"
                        property bool shown: false
                        anchors.left: parent.left
                        anchors.leftMargin: 40
                        anchors.right: reveal.left
                        anchors.rightMargin: 4
                        anchors.verticalCenter: parent.verticalCenter
                        pal: page.pal
                        secret: true
                        revealed: shown
                        placeholderText: qsTr("Password")
                        Accessible.name: qsTr("Password")
                        onTextEdited: unlock.passwordEdited()
                        onAccepted: unlock.unlock()
                        Keys.onEscapePressed: unlock.escape()
                        // Caps Lock warning, as the Classic password field shows
                        Keys.onPressed: (event) => { page.capsLock = unlock.capsLockOn(); event.accepted = false }
                        Keys.onReleased: (event) => { page.capsLock = unlock.capsLockOn(); event.accepted = false }
                        onActiveFocusChanged: page.capsLock = activeFocus && unlock.capsLockOn()
                        // A password left shown is masked again after a while
                        Timer { interval: 60000; running: passwordInput.shown; onTriggered: passwordInput.shown = false }
                    }
                    IconButton {
                        id: reveal
                        anchors.right: parent.right
                        anchors.rightMargin: 8
                        anchors.verticalCenter: parent.verticalCenter
                        iconName: passwordInput.shown ? "eye-off" : "eye"
                        text: passwordInput.shown ? qsTr("Hide password") : qsTr("Show password")
                        pal: page.pal
                        onClicked: passwordInput.shown = !passwordInput.shown
                    }
                }

                RowLayout {
                    objectName: "modernQuickUnlockCapsLock"
                    visible: page.capsLock
                    Layout.fillWidth: true
                    spacing: 8
                    ModernIcon { name: "keyboard"; size: 15; color: page.pal.warning }
                    Text {
                        textFormat: Text.PlainText
                        Layout.fillWidth: true
                        text: qsTr("Caps Lock is on")
                        font: theme.captionFont
                        color: page.pal.warning
                        Accessible.role: Accessible.AlertMessage
                        Accessible.name: text
                    }
                }

                // Key file: the path is masked in the standard page and not shown here either
                RowLayout {
                    objectName: "modernQuickUnlockKeyFile"
                    Layout.fillWidth: true
                    spacing: 8
                    ModernIcon { name: "paperclip"; size: 15; color: page.pal.textSecondary }
                    Text {
                        textFormat: Text.PlainText
                        Layout.fillWidth: true
                        text: page.st.hasKeyFile ? qsTr("Key file selected") : qsTr("No key file")
                        font: theme.bodyFont
                        color: page.st.hasKeyFile ? page.pal.textPrimary : page.pal.textSecondary
                    }
                    TextButton {
                        objectName: "modernQuickUnlockBrowseKeyFile"
                        text: page.st.hasKeyFile ? qsTr("Change…") : qsTr("I have a key file")
                        pal: page.pal
                        onClicked: unlock.browseKeyFile()
                    }
                    IconButton {
                        objectName: "modernQuickUnlockClearKeyFile"
                        visible: page.st.hasKeyFile === true
                        iconName: "x"
                        text: qsTr("Remove key file")
                        pal: page.pal
                        onClicked: unlock.clearKeyFile()
                    }
                }

                // Hardware key (YubiKey / OnlyKey challenge-response)
                ColumnLayout {
                    objectName: "modernQuickUnlockHardware"
                    Layout.fillWidth: true
                    spacing: 6
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        ModernIcon { name: "shield"; size: 15; color: page.pal.textSecondary }
                        Text {
                            textFormat: Text.PlainText
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            text: page.st.hardwareKeyBusy ? qsTr("Looking for hardware keys…")
                                  : page.st.hardwareKeyAvailable ? (page.st.hardwareKeyLabel || "")
                                  : (page.st.hardwareKeyMessage || qsTr("No hardware key"))
                            font: theme.bodyFont
                            color: page.st.hardwareKeyAvailable ? page.pal.textPrimary : page.pal.textSecondary
                        }
                        Toggle {
                            objectName: "modernQuickUnlockUseHardwareKey"
                            visible: page.st.hardwareKeyAvailable === true
                            checked: page.st.useHardwareKey === true
                            text: qsTr("Use hardware key")
                            pal: page.pal
                            onClicked: unlock.setUseHardwareKey(checked)
                        }
                        IconButton {
                            objectName: "modernQuickUnlockRefreshHardware"
                            enabled: !page.st.hardwareKeyBusy
                            iconName: "reset"
                            text: qsTr("Refresh hardware keys")
                            pal: page.pal
                            onClicked: unlock.refreshHardwareKeys()
                        }
                    }
                    Dropdown {
                        objectName: "modernQuickUnlockHardwareKeys"
                        visible: page.st.hardwareKeyAvailable === true && (page.st.hardwareKeys || []).length > 1
                        enabled: page.st.useHardwareKey === true
                        Layout.fillWidth: true
                        pal: page.pal
                        model: page.st.hardwareKeys || []
                        currentIndex: page.st.hardwareKeyIndex ?? -1
                        onActivated: (index) => unlock.setHardwareKeyIndex(index)
                    }
                }

                TextButton {
                    objectName: "modernQuickUnlockButton"
                    Layout.fillWidth: true
                    Layout.topMargin: 6
                    implicitHeight: 44
                    primary: true
                    text: page.st.busy ? qsTr("Unlocking…") : qsTr("Unlock")
                    pal: page.pal
                    onClicked: unlock.unlock()
                }
            }
        }
    }
}
