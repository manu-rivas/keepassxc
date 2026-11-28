// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickUnlockScreen for the contract.

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import org.keepassxc.modern as Modern

// Unlock screen: a centered card over the standard DatabaseOpenWidget, which does the unlocking. The password
// only lives in passwordInput (and in the hidden standard field); it is never a property of this page.
Rectangle {
    id: page
    objectName: "modernQuickUnlockRoot"
    readonly property var pal: theme.main
    readonly property var st: unlock ? unlock.state : ({})
    property bool capsLock: false
    // Key file and hardware key stay folded away until they are in use or asked for
    property bool moreOptions: false
    readonly property bool additionalKeys: moreOptions || st.hasKeyFile === true || st.useHardwareKey === true
    readonly property bool failed: !!st.message && st.message.type === "error"
    onFailedChanged: if (failed) shake.restart()
    // Each database unlocks in its own color (Database Settings > General > color); without one, the accent
    readonly property color tone: /^#[0-9a-fA-F]{6}$/.test(st.color || "") ? st.color : pal.accent
    function lum(c) { return 0.299 * c.r + 0.587 * c.g + 0.114 * c.b }
    readonly property color toneText: lum(tone) > 0.6 ? "#1d1d1f" : "#ffffff"
    // The card is the lighter of the two surfaces of the theme, the page the other one
    readonly property bool surfaceIsLighter: lum(pal.surface) >= lum(pal.content)
    readonly property color cardColor: surfaceIsLighter ? pal.surface : pal.content
    readonly property color fieldColor: surfaceIsLighter ? pal.content : pal.surface
    color: surfaceIsLighter ? pal.content : pal.surface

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

    // The database's color washes the whole page, with two soft shapes for depth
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
        anchors.verticalCenterOffset: -16
        width: Math.min(440, parent.width - 48)
        height: card.height
        transform: Translate { id: nudge }
        // A wrong password shakes the card, as a login window does
        SequentialAnimation {
            id: shake
            NumberAnimation { target: nudge; property: "x"; to: -9; duration: 50 }
            NumberAnimation { target: nudge; property: "x"; to: 8; duration: 70 }
            NumberAnimation { target: nudge; property: "x"; to: -5; duration: 70 }
            NumberAnimation { target: nudge; property: "x"; to: 0; duration: 60 }
        }
        // Appears with a short rise
        opacity: 0
        Component.onCompleted: appear.start()
        ParallelAnimation {
            id: appear
            NumberAnimation { target: stage; property: "opacity"; from: 0; to: 1; duration: 220 }
            NumberAnimation { target: nudge; property: "y"; from: 10; to: 0; duration: 260; easing.type: Easing.OutCubic }
        }

        // Shadow: many thin translucent rounds, wider and fainter each (no effects module needed)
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
        height: column.implicitHeight + 80
        radius: 24
        color: page.cardColor
        border.width: page.pal.dark ? 1 : 0
        border.color: page.pal.border
        enabled: !page.st.busy

        ColumnLayout {
            id: column
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 40
            spacing: 18

            // ---- Header
            Rectangle {
                Layout.alignment: Qt.AlignHCenter
                implicitWidth: 72
                implicitHeight: 72
                radius: 36
                color: Qt.rgba(page.tone.r, page.tone.g, page.tone.b, page.pal.dark ? 0.24 : 0.14)
                // A ring in the database's color
                Rectangle {
                    anchors.fill: parent
                    anchors.margins: -5
                    radius: width / 2
                    color: "transparent"
                    border.width: 1.5
                    border.color: Qt.rgba(page.tone.r, page.tone.g, page.tone.b, 0.35)
                }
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
                    size: 30
                    color: page.tone
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                Layout.topMargin: 4
                spacing: 6
                Text {
                    objectName: "modernQuickUnlockTitle"
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                    text: page.st.title || ""
                    font.family: theme.headlineFont.family
                    font.pixelSize: 24
                    font.weight: Font.DemiBold
                    color: page.pal.textPrimary
                }
                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    textFormat: Text.PlainText
                    text: page.st.quickUnlock === true ? qsTr("Locked. Unlock it to continue.")
                                                       : qsTr("Enter your password to unlock it.")
                    font: theme.bodyFont
                    color: page.pal.textSecondary
                }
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
                    font: theme.captionFont
                    color: page.pal.textPrimary
                }
                IconButton {
                    id: closeMessage
                    anchors.right: parent.right
                    anchors.rightMargin: 4
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "x"
                    iconSize: 14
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
                    implicitHeight: 46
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

            // ---- Password
            ColumnLayout {
                visible: page.st.quickUnlock !== true
                Layout.fillWidth: true
                spacing: 12

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 52
                    radius: 14
                    color: page.fieldColor
                    border.width: passwordInput.activeFocus ? 2 : 1
                    border.color: page.failed ? page.pal.error
                                  : passwordInput.activeFocus ? page.tone : page.pal.border
                    Behavior on border.color { ColorAnimation { duration: 120 } }
                    ModernIcon {
                        x: 14
                        anchors.verticalCenter: parent.verticalCenter
                        name: "key"
                        size: 16
                        color: passwordInput.activeFocus ? page.tone : page.pal.textSecondary
                    }
                    // Not a TextField: the typed password cannot be read from QML (see SecretInput)
                    Modern.SecretInput {
                        id: passwordInput
                        objectName: "modernQuickUnlockPassword"
                        property bool shown: false
                        anchors.left: parent.left
                        anchors.leftMargin: 42
                        anchors.right: reveal.left
                        anchors.rightMargin: 4
                        anchors.verticalCenter: parent.verticalCenter
                        revealed: shown
                        font: theme.bodyFont
                        revealedFont: theme.monoFont
                        color: page.pal.cardText
                        placeholderColor: page.pal.textTertiary
                        selectionColor: Qt.rgba(page.tone.r, page.tone.g, page.tone.b, 0.35)
                        placeholderText: qsTr("Password")
                        Accessible.role: Accessible.EditableText
                        Accessible.name: qsTr("Password")
                        Accessible.passwordEdit: true
                        Accessible.focusable: true
                        onEdited: unlock.passwordEdited()
                        onAccepted: unlock.unlock()
                        Keys.onEscapePressed: unlock.escape()
                        // Caps Lock warning, as the Classic password field shows
                        Keys.onPressed: (event) => { page.capsLock = unlock.capsLockOn(); event.accepted = false }
                        Keys.onReleased: (event) => { page.capsLock = unlock.capsLockOn(); event.accepted = false }
                        // Keystrokes are shielded from other processes while it has focus (macOS Secure Event
                        // Input), as PasswordWidget does in the Classic UI
                        onActiveFocusChanged: {
                            page.capsLock = activeFocus && unlock.capsLockOn()
                            inputGuard.protect(passwordInput, activeFocus)
                        }
                        // A password left shown is masked again after a while
                        Timer { interval: 60000; running: passwordInput.shown; onTriggered: passwordInput.shown = false }
                    }
                    IconButton {
                        id: reveal
                        anchors.right: parent.right
                        anchors.rightMargin: 6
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
                    Layout.topMargin: -4
                    spacing: 6
                    ModernIcon { name: "alert-triangle"; size: 14; color: page.pal.warning }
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

                AbstractButton {
                    id: unlockButton
                    objectName: "modernQuickUnlockButton"
                    Layout.fillWidth: true
                    implicitHeight: 50
                    hoverEnabled: true
                    text: page.st.busy ? qsTr("Unlocking…") : qsTr("Unlock")
                    Accessible.name: text
                    onClicked: unlock.unlock()
                    Keys.onReturnPressed: unlock.unlock()
                    Keys.onEnterPressed: unlock.unlock()
                    contentItem: Text {
                        textFormat: Text.PlainText
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        text: unlockButton.text
                        font.family: theme.bodyStrongFont.family
                        font.pixelSize: 15
                        font.weight: Font.DemiBold
                        color: page.toneText
                    }
                    background: Rectangle {
                        radius: 14
                        color: unlockButton.pressed ? Qt.darker(page.tone, 1.18)
                               : unlockButton.hovered ? Qt.darker(page.tone, 1.08) : page.tone
                        border.width: unlockButton.visualFocus ? 2 : 0
                        border.color: page.pal.textPrimary
                        Behavior on color { ColorAnimation { duration: 100 } }
                    }
                }

                // ---- Additional keys, folded away unless in use
                AbstractButton {
                    id: moreButton
                    objectName: "modernQuickUnlockMore"
                    visible: !(page.st.hasKeyFile === true || page.st.useHardwareKey === true)
                    Layout.alignment: Qt.AlignHCenter
                    hoverEnabled: true
                    text: page.moreOptions ? qsTr("Hide key file and hardware key") : qsTr("Use a key file or hardware key")
                    Accessible.name: text
                    contentItem: Text {
                        textFormat: Text.PlainText
                        text: moreButton.text
                        font: theme.captionFont
                        color: moreButton.hovered || moreButton.visualFocus ? page.tone : page.pal.textSecondary
                    }
                    background: Item {}
                    onClicked: {
                        page.moreOptions = !page.moreOptions
                        if (page.moreOptions)
                            unlock.refreshHardwareKeys()
                    }
                }

                Rectangle {
                    visible: page.additionalKeys
                    Layout.fillWidth: true
                    implicitHeight: keysColumn.implicitHeight + 20
                    radius: 14
                    color: page.fieldColor
                    border.width: 1
                    border.color: page.pal.border

                    ColumnLayout {
                        id: keysColumn
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.leftMargin: 12
                        anchors.rightMargin: 6
                        spacing: 4

                        // Key file: the path is masked in the standard page and not shown here either
                        RowLayout {
                            objectName: "modernQuickUnlockKeyFile"
                            Layout.fillWidth: true
                            spacing: 8
                            ModernIcon { name: "file"; size: 15; color: page.st.hasKeyFile ? page.pal.accent : page.pal.textSecondary }
                            Text {
                                textFormat: Text.PlainText
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                text: page.st.hasKeyFile ? qsTr("Key file selected") : qsTr("Key file")
                                font: theme.bodyFont
                                color: page.st.hasKeyFile ? page.pal.textPrimary : page.pal.textSecondary
                            }
                            TextButton {
                                objectName: "modernQuickUnlockBrowseKeyFile"
                                text: page.st.hasKeyFile ? qsTr("Change…") : qsTr("Choose…")
                                pal: page.pal
                                onClicked: unlock.browseKeyFile()
                            }
                            IconButton {
                                objectName: "modernQuickUnlockClearKeyFile"
                                visible: page.st.hasKeyFile === true
                                iconName: "x"
                                iconSize: 14
                                text: qsTr("Remove key file")
                                pal: page.pal
                                onClicked: unlock.clearKeyFile()
                            }
                        }
                        Rectangle { Layout.fillWidth: true; Layout.rightMargin: 6; implicitHeight: 1; color: page.pal.border }

                        // Hardware key (YubiKey / OnlyKey challenge-response)
                        ColumnLayout {
                            objectName: "modernQuickUnlockHardware"
                            Layout.fillWidth: true
                            spacing: 6
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                ModernIcon { name: "usb"; size: 15; color: page.st.useHardwareKey ? page.pal.accent : page.pal.textSecondary }
                                Text {
                                    textFormat: Text.PlainText
                                    Layout.fillWidth: true
                                    elide: Text.ElideRight
                                    text: page.st.hardwareKeyBusy ? qsTr("Looking for hardware keys…")
                                          : page.st.hardwareKeyAvailable ? (page.st.hardwareKeyLabel || "")
                                          : (page.st.hardwareKeyMessage || qsTr("No hardware key found"))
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
                                    iconName: "refresh"
                                    iconSize: 14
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
                                Layout.rightMargin: 6
                                Layout.bottomMargin: 4
                                pal: page.pal
                                model: page.st.hardwareKeys || []
                                currentIndex: page.st.hardwareKeyIndex ?? -1
                                onActivated: (index) => unlock.setHardwareKeyIndex(index)
                            }
                        }
                    }
                }
            }
        }

        // Unlocking: the card dims and a thin bar runs along its top edge
        Rectangle {
            anchors.fill: parent
            radius: card.radius
            visible: page.st.busy === true
            color: Qt.rgba(page.cardColor.r, page.cardColor.g, page.cardColor.b, 0.55)
            Rectangle {
                id: runner
                y: 0
                width: 90
                height: 3
                radius: 1.5
                color: page.tone
                NumberAnimation on x {
                    running: page.st.busy === true
                    loops: Animation.Infinite
                    from: card.radius
                    to: card.width - card.radius - runner.width
                    duration: 900
                    easing.type: Easing.InOutQuad
                }
            }
        }
    }

        // Which file this is, under the card
        Row {
            anchors.top: card.bottom
            anchors.topMargin: 22
            anchors.horizontalCenter: card.horizontalCenter
            spacing: 6
            ModernIcon { anchors.verticalCenter: parent.verticalCenter; name: "folder"; size: 13; color: page.pal.textTertiary }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth, card.width - 24)
                elide: Text.ElideMiddle
                textFormat: Text.PlainText
                text: page.st.fileName || ""
                font: theme.captionFont
                color: page.pal.textTertiary
            }
        }
    }

    // Another open database can be reached without unlocking this one (with tabs, from the tab strip)
    DatabaseSwitcher {
        objectName: "modernQuickUnlockSwitcher"
        visible: !chrome.databaseTabs
        x: 16
        y: 12 + chrome.titleInset
        z: 10
        width: Math.min(260, page.width - 32)
        pal: page.pal
        framed: true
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
        pal: page.pal
        onClicked: chrome.showMainMenu()
    }
}
