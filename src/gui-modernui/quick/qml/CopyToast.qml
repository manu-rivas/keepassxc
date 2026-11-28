// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickBridge for the contract.

import QtQuick
import QtQuick.Controls.Basic

// Copy feedback mirroring the existing clipboard countdown (status message only, never the copied value)
Rectangle {
    id: toast
    objectName: "modernQuickToast"
    readonly property var pal: theme.main
    property real progress: 1.0
    property string title: qsTr("Copied to clipboard")
    property string message
    property bool showing: false

    implicitWidth: Math.min(row.implicitWidth + 32, 520)
    implicitHeight: 48
    radius: theme.radiusLg
    color: pal.textPrimary
    opacity: showing ? 1 : 0
    visible: opacity > 0
    transform: Translate { y: toast.showing ? 0 : 12; Behavior on y { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } } }
    Behavior on opacity { NumberAnimation { duration: 180 } }
    Behavior on progress { NumberAnimation { duration: 300 } }
    Accessible.role: Accessible.AlertMessage
    Accessible.name: title

    Row {
        id: row
        anchors.verticalCenter: parent.verticalCenter
        x: 16
        spacing: 10
        ModernIcon { anchors.verticalCenter: parent.verticalCenter; name: "check"; size: 16; color: toast.pal.accent }
        Text {
            textFormat: Text.PlainText
            anchors.verticalCenter: parent.verticalCenter
            text: toast.title
            font: theme.bodyStrongFont
            color: toast.pal.content
        }
        Text {
            textFormat: Text.PlainText
            anchors.verticalCenter: parent.verticalCenter
            text: toast.message
            visible: text.length > 0
            font: theme.captionFont
            color: Qt.rgba(toast.pal.content.r, toast.pal.content.g, toast.pal.content.b, 0.7)
        }
        AbstractButton {
            id: clearButton
            anchors.verticalCenter: parent.verticalCenter
            visible: toast.progress > 0 && toast.title !== qsTr("Clipboard cleared")
            text: qsTr("Clear now")
            hoverEnabled: true
            Accessible.name: text
            contentItem: Text {
                textFormat: Text.PlainText
                text: clearButton.text
                font: theme.bodyStrongFont
                color: toast.pal.accent
                opacity: clearButton.hovered ? 1 : 0.85
            }
            background: Item {}
            onClicked: kpxc.clearClipboard()
        }
    }

    // Countdown until the clipboard is cleared
    Rectangle {
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.leftMargin: toast.radius / 2
        height: 3
        radius: 1.5
        width: (parent.width - toast.radius) * toast.progress
        color: toast.pal.accent
        visible: toast.progress > 0
    }

    Timer {
        id: hideTimer
        interval: 1600
        onTriggered: toast.showing = false
    }

    Connections {
        target: kpxc
        function onClipboardCountdown(percentage, message) {
            if (percentage < 0) {
                toast.title = qsTr("Clipboard cleared")
                toast.message = ""
                toast.progress = 0
                hideTimer.restart()
            } else {
                hideTimer.stop()
                toast.title = qsTr("Copied to clipboard")
                toast.message = message
                toast.progress = percentage / 100
                toast.showing = true
            }
        }
    }
}
