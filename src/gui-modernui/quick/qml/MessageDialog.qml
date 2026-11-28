// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickMessageDialog for the contract.

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// A question or a warning of the Modern UI: what happened, and the answers. The text is plain text.
Rectangle {
    id: page
    objectName: "modernQuickMessageRoot"
    readonly property var pal: theme.details
    readonly property bool alarming: dialog.kind === "warning" || dialog.kind === "critical"
    readonly property color tone: dialog.kind === "critical" ? pal.error : dialog.kind === "warning" ? pal.warning : pal.accent
    color: pal.surface

    Keys.onEscapePressed: dialog.dismiss()
    onImplicitHeightChanged: dialog.fitHeight(Math.ceil(implicitHeight))
    Component.onCompleted: {
        dialog.fitHeight(Math.ceil(implicitHeight))
        // The default answer takes the keyboard
        for (let i = 0; i < answers.count; ++i) {
            const button = answers.itemAt(i)
            if (button && button.isDefault)
                button.forceActiveFocus()
        }
    }
    implicitHeight: content.implicitHeight + 48

    ColumnLayout {
        id: content
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 24
        spacing: 20

        RowLayout {
            Layout.fillWidth: true
            spacing: 16
            Rectangle {
                Layout.alignment: Qt.AlignTop
                Layout.preferredWidth: 40
                Layout.preferredHeight: 40
                radius: 20
                color: Qt.rgba(page.tone.r, page.tone.g, page.tone.b, page.pal.dark ? 0.24 : 0.14)
                ModernIcon {
                    anchors.centerIn: parent
                    name: page.alarming ? "alert-triangle" : "help-circle"
                    size: 20
                    color: page.tone
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6
                Text {
                    textFormat: Text.PlainText
                    objectName: "modernQuickMessageTitle"
                    Layout.fillWidth: true
                    visible: text.length > 0
                    text: dialog.title
                    wrapMode: Text.WordWrap
                    font: theme.titleFont
                    color: page.pal.cardText
                    Accessible.role: Accessible.Heading
                    Accessible.name: text
                }
                Text {
                    textFormat: Text.PlainText
                    objectName: "modernQuickMessageText"
                    Layout.fillWidth: true
                    text: dialog.text
                    wrapMode: Text.Wrap
                    lineHeight: 1.15
                    font: theme.bodyFont
                    color: page.pal.cardTextSecondary
                    Accessible.role: Accessible.AlertMessage
                    Accessible.name: text
                }
            }
        }

        // Answers, right aligned; they wrap when there are many
        Flow {
            Layout.fillWidth: true
            layoutDirection: Qt.RightToLeft
            spacing: 10
            Repeater {
                id: answers
                // Right-to-left flow: the default answer, last in the list, comes first so it ends up rightmost
                model: dialog.buttons.slice().reverse()
                AbstractButton {
                    id: answer
                    required property var modelData
                    readonly property bool isDefault: modelData.primary === true
                    readonly property bool destructive: modelData.destructive === true
                    readonly property color fill: destructive ? page.pal.error : page.pal.accent
                    objectName: "modernQuickMessageButton"
                    implicitHeight: 36
                    implicitWidth: Math.max(88, label.implicitWidth + 32)
                    focusPolicy: Qt.StrongFocus
                    hoverEnabled: true
                    text: modelData.text
                    Accessible.name: text
                    Accessible.role: Accessible.Button
                    onClicked: dialog.choose(modelData.id)
                    Keys.onReturnPressed: dialog.choose(modelData.id)
                    Keys.onEnterPressed: dialog.choose(modelData.id)
                    Keys.onEscapePressed: dialog.dismiss()
                    background: Rectangle {
                        radius: theme.radiusMd
                        color: answer.isDefault
                               ? (answer.down ? Qt.darker(answer.fill, 1.18) : answer.hovered ? Qt.darker(answer.fill, 1.08) : answer.fill)
                               : (answer.down ? page.pal.surfaceSelected : answer.hovered ? page.pal.surfaceHover : "transparent")
                        border.width: answer.visualFocus ? 2 : (answer.isDefault ? 0 : 1)
                        border.color: answer.visualFocus ? page.pal.focusRing
                                      : (answer.destructive ? Qt.rgba(page.pal.error.r, page.pal.error.g, page.pal.error.b, 0.5) : page.pal.border)
                    }
                    contentItem: Text {
                        id: label
                        textFormat: Text.PlainText
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        text: answer.text
                        font: theme.bodyStrongFont
                        color: answer.isDefault ? "#ffffff" : (answer.destructive ? page.pal.error : page.pal.cardText)
                    }
                }
            }
        }
    }
}
