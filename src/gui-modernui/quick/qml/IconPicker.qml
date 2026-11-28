// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickBridge for the contract.

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Icon grid: the database's built-in icons and its custom icons, plus "Add image…".
// `library` is a QuickIconLibrary. The selection is (iconNumber, iconUuid); a custom icon wins when set.
ColumnLayout {
    id: picker
    property var library
    property int iconNumber: 0
    property string iconUuid: ""
    property var pal: theme.details
    signal picked(int number, string uuid)

    spacing: 8

    component IconCell: AbstractButton {
        id: cell
        property string source
        property bool selected: false
        implicitWidth: 40
        implicitHeight: 40
        hoverEnabled: true
        focusPolicy: Qt.TabFocus
        Accessible.role: Accessible.RadioButton
        Accessible.checked: selected
        background: Rectangle {
            radius: theme.radiusMd
            color: cell.selected ? Qt.rgba(picker.pal.accent.r, picker.pal.accent.g, picker.pal.accent.b, 0.16)
                                 : cell.hovered ? picker.pal.surfaceHover : "transparent"
            border.width: cell.selected || cell.visualFocus ? 2 : 0
            border.color: cell.visualFocus ? picker.pal.focusRing : picker.pal.accent
        }
        contentItem: Item {
            Image {
                anchors.centerIn: parent
                width: 24
                height: 24
                sourceSize: Qt.size(24 * Screen.devicePixelRatio, 24 * Screen.devicePixelRatio)
                source: cell.source
            }
        }
    }

    Text {
        textFormat: Text.PlainText
        visible: picker.library && picker.library.customIcons.length > 0
        text: qsTr("Custom icons")
        font: theme.captionFont
        color: picker.pal.cardTextSecondary
    }
    Flow {
        Layout.fillWidth: true
        spacing: 4
        visible: picker.library && picker.library.customIcons.length > 0
        Repeater {
            model: picker.library ? picker.library.customIcons : []
            delegate: IconCell {
                required property string modelData
                source: picker.library.customSource(modelData)
                selected: picker.iconUuid === modelData
                text: qsTr("Custom icon")
                Accessible.name: text
                onClicked: picker.picked(picker.iconNumber, modelData)
            }
        }
    }
    Text {
        textFormat: Text.PlainText
        text: qsTr("Standard icons")
        font: theme.captionFont
        color: picker.pal.cardTextSecondary
    }
    Flow {
        objectName: "modernQuickIconGrid"
        Layout.fillWidth: true
        spacing: 4
        Repeater {
            model: picker.library ? picker.library.builtinCount : 0
            delegate: IconCell {
                required property int index
                source: picker.library.builtinSource(index)
                selected: picker.iconUuid.length === 0 && picker.iconNumber === index
                text: qsTr("Icon %1").arg(index)
                Accessible.name: text
                onClicked: picker.picked(index, "")
            }
        }
    }
    TextButton {
        objectName: "modernQuickIconAdd"
        text: qsTr("Add image…")
        iconName: "image"
        pal: picker.pal
        onClicked: {
            const uuid = picker.library.addFromFile()
            if (uuid.length > 0)
                picker.picked(picker.iconNumber, uuid)
        }
    }
}
