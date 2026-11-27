// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickBridge for the contract.

import QtQuick
import QtQuick.Controls.Basic

// Numeric input in the style of the other editor inputs (from..to; value is an int)
Rectangle {
    id: numberBox
    property string label
    property var pal: theme.details
    property int from: 0
    property int to: 100
    property int value: 0
    signal edited()
    implicitWidth: 120
    implicitHeight: 34
    radius: theme.radiusMd
    color: numberBox.pal.background
    border.width: 1
    border.color: numberInput.activeFocus ? numberBox.pal.accent : numberBox.pal.border
    onValueChanged: if (!numberInput.activeFocus) numberInput.text = String(value)
    Component.onCompleted: numberInput.text = String(value)
    PlainInput {
        id: numberInput
        anchors.fill: parent
        anchors.leftMargin: 10
        anchors.rightMargin: 10
        pal: numberBox.pal
        font: theme.monoFont
        validator: IntValidator { bottom: numberBox.from; top: numberBox.to }
        Accessible.name: numberBox.label
        onTextEdited: {
            const v = parseInt(text)
            if (!isNaN(v)) {
                numberBox.value = Math.max(numberBox.from, Math.min(numberBox.to, v))
                numberBox.edited()
            }
        }
        onEditingFinished: text = String(numberBox.value)
    }
}
