// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickBridge for the contract.

import QtQuick
import QtQuick.Controls.Basic

// Segmented control: options [{value, label}], emits activated(value)
Rectangle {
    id: control
    property var options: []
    property string value
    property var pal: theme.main
    signal activated(string value)

    implicitHeight: 32
    implicitWidth: row.implicitWidth + 4
    radius: theme.radiusMd
    color: pal.surfaceHover
    Row {
        id: row
        anchors.centerIn: parent
        spacing: 2
        Repeater {
            model: control.options
            delegate: AbstractButton {
                id: segment
                required property var modelData
                readonly property bool active: control.value === modelData.value
                implicitHeight: 28
                implicitWidth: label.implicitWidth + 24
                hoverEnabled: true
                focusPolicy: Qt.TabFocus
                text: modelData.label
                Accessible.name: text
                Accessible.role: Accessible.RadioButton
                Accessible.checked: active
                onClicked: control.activated(modelData.value)
                background: Rectangle {
                    radius: theme.radiusSm
                    color: segment.active ? control.pal.content : "transparent"
                    border.width: segment.visualFocus ? 2 : (segment.active ? 1 : 0)
                    border.color: segment.visualFocus ? control.pal.focusRing : control.pal.border
                    Behavior on color { ColorAnimation { duration: 120 } }
                }
                contentItem: Text {
                    textFormat: Text.PlainText
                    id: label
                    text: segment.text
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    font: segment.active ? theme.bodyStrongFont : theme.bodyFont
                    color: segment.active ? control.pal.textPrimary : control.pal.textSecondary
                }
            }
        }
    }
}
