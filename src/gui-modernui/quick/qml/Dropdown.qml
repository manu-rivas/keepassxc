// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickBridge for the contract.

import QtQuick
import QtQuick.Controls.Basic

// Drop-down in the style of the other editor inputs
ComboBox {
    id: dropdown
    property var pal: theme.details
    // Option text for string models and for object models with a textRole
    function labelOf(data) {
        const text = dropdown.textRole && data && typeof data === "object" ? data[dropdown.textRole] : data
        return text === undefined || text === null ? "" : String(text)
    }
    implicitHeight: 34
    font: theme.bodyFont
    background: Rectangle {
        radius: theme.radiusMd
        color: dropdown.hovered ? dropdown.pal.surfaceHover : dropdown.pal.background
        border.width: 1
        border.color: dropdown.activeFocus ? dropdown.pal.accent : dropdown.pal.border
    }
    contentItem: Text {
        textFormat: Text.PlainText
        leftPadding: 10
        rightPadding: 28
        verticalAlignment: Text.AlignVCenter
        text: dropdown.displayText.length > 0 ? dropdown.displayText : qsTr("None")
        font: dropdown.font
        color: dropdown.displayText.length > 0 ? dropdown.pal.cardText : dropdown.pal.textTertiary
        elide: Text.ElideMiddle
    }
    indicator: ModernIcon {
        x: dropdown.width - width - 10
        anchors.verticalCenter: parent.verticalCenter
        name: "chevron-down"
        size: 14
        color: dropdown.pal.textSecondary
    }
    delegate: ItemDelegate {
        id: option
        required property var modelData
        required property int index
        width: ListView.view ? ListView.view.width : dropdown.width
        height: 30
        highlighted: dropdown.highlightedIndex === index
        contentItem: Text {
            textFormat: Text.PlainText
            text: dropdown.labelOf(option.modelData).length > 0 ? dropdown.labelOf(option.modelData) : qsTr("None")
            font: theme.bodyFont
            color: dropdown.labelOf(option.modelData).length > 0 ? dropdown.pal.cardText : dropdown.pal.textTertiary
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideMiddle
        }
        background: Rectangle {
            radius: theme.radiusSm
            color: option.highlighted ? dropdown.pal.surfaceHover : "transparent"
        }
    }
    popup: Popup {
        y: dropdown.height + 4
        width: dropdown.width
        padding: 4
        implicitHeight: Math.min(contentItem.implicitHeight + 8, 240)
        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: dropdown.popup.visible ? dropdown.delegateModel : null
            currentIndex: dropdown.highlightedIndex
        }
        background: Rectangle {
            radius: theme.radiusMd
            color: dropdown.pal.surface
            border.width: 1
            border.color: dropdown.pal.border
        }
    }
}
