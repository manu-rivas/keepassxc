// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickBridge for the contract.

import QtQuick
import QtQuick.Layouts

// Tags as removable chips plus an input; Enter or comma adds, Backspace on an empty input removes the last.
// Suggestions come from the tags already used in the database.
ColumnLayout {
    id: editor
    property var pal: theme.details
    property var tags: []
    property var knownTags: []
    signal edited()
    spacing: 6

    function addTag(text) {
        const tag = text.trim().replace(/,$/, "").trim()
        if (tag.length === 0 || tags.indexOf(tag) >= 0) return
        tags = tags.concat([tag])
        edited()
    }
    function removeTag(index) {
        const copy = tags.slice()
        copy.splice(index, 1)
        tags = copy
        edited()
    }

    Flow {
        Layout.fillWidth: true
        spacing: 6
        Repeater {
            model: editor.tags
            delegate: TagChip {
                required property string modelData
                required property int index
                text: modelData
                pal: editor.pal
                removable: true
                onRemoveClicked: editor.removeTag(index)
            }
        }
        PlainInput {
            id: input
            objectName: "modernQuickTagInput"
            width: Math.max(120, implicitWidth)
            height: 26
            pal: editor.pal
            placeholderText: editor.tags.length === 0 ? qsTr("Add tags") : qsTr("Add")
            Accessible.name: qsTr("Add tag")
            onAccepted: { editor.addTag(text); text = "" }
            onTextEdited: if (text.endsWith(",")) { editor.addTag(text); text = "" }
            Keys.onPressed: (event) => {
                if (event.key === Qt.Key_Backspace && text.length === 0 && editor.tags.length > 0) {
                    editor.removeTag(editor.tags.length - 1)
                    event.accepted = true
                }
            }
        }
    }
    // Suggestions while typing
    Flow {
        Layout.fillWidth: true
        spacing: 6
        visible: input.text.length > 0 && suggestions.count > 0
        Repeater {
            id: suggestions
            model: editor.knownTags.filter(t => t.toLowerCase().startsWith(input.text.toLowerCase())
                                                && editor.tags.indexOf(t) < 0).slice(0, 6)
            delegate: Rectangle {
                required property string modelData
                radius: height / 2
                implicitHeight: 24
                implicitWidth: suggestionText.implicitWidth + 16
                color: "transparent"
                border.width: 1
                border.color: editor.pal.border
                Text {
                    textFormat: Text.PlainText
                    id: suggestionText
                    anchors.centerIn: parent
                    text: modelData
                    font: theme.captionFont
                    color: editor.pal.textSecondary
                }
                TapHandler { onTapped: { editor.addTag(modelData); input.text = "" } }
            }
        }
    }
}
