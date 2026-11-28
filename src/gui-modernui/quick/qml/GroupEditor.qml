// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickBridge for the contract.

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Group editor in the details column, matching the entry editor: icon and big name, then cards for notes,
// expiry, search and Auto-Type behavior, icon and browser integration. KeeShare and properties stay in the
// standard editor ("Advanced").
Rectangle {
    id: view
    objectName: "modernQuickGroupEditor"
    required property var editor
    readonly property var pal: theme.details
    property int iconNumber: 0
    property string iconUuid: ""
    property string applyIconTo: "none"
    property string groupColor: ""
    color: pal.background

    function markEdited() { editor.modified = true }

    // The database is about to lock or reload and the user chose to keep these changes
    Connections {
        target: view.editor
        function onCommitRequested() { view.save() }
    }
    function triOptions(inherited) {
        return [{ value: "0", label: inherited ? qsTr("Inherit (on)") : qsTr("Inherit (off)") },
                { value: "1", label: qsTr("On") },
                { value: "2", label: qsTr("Off") }]
    }
    function form() {
        const browser = {}
        for (let i = 0; i < browserRepeater.count; ++i) {
            const row = browserRepeater.itemAt(i)
            if (row)
                browser[row.optionKey] = row.value
        }
        return {
            name: nameInput.text,
            notes: notesInput.text,
            expires: expiresToggle.checked,
            expiry: expiryInput.text,
            searching: Number(searchControl.value),
            autoType: Number(autoTypeControl.value),
            customSequence: customSequenceToggle.checked,
            sequence: sequenceInput.text,
            iconNumber: iconNumber,
            iconUuid: iconUuid,
            applyIconTo: applyIconTo,
            color: groupColor,
            browser: browser
        }
    }
    function save() { return editor.save(form()) }

    Component.onCompleted: {
        nameInput.text = editor.name
        notesInput.text = editor.notes
        expiresToggle.checked = editor.expires
        expiryInput.text = editor.expiry
        searchControl.value = String(editor.searching)
        autoTypeControl.value = String(editor.autoType)
        customSequenceToggle.checked = editor.customSequence
        sequenceInput.text = editor.sequence
        iconNumber = editor.iconNumber
        iconUuid = editor.iconUuid
        groupColor = editor.color
        nameInput.forceActiveFocus()
        if (editor.creating)
            nameInput.selectAll()
    }

    Keys.onPressed: (event) => {
        if (event.key === Qt.Key_Escape) {
            editor.cancel()
            event.accepted = true
        } else if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter)
                   && (event.modifiers & Qt.ControlModifier)) {
            view.save()
            event.accepted = true
        }
    }

    component Card: Rectangle {
        Layout.fillWidth: true
        radius: theme.radiusLg + 2
        color: view.pal.surface
        border.width: 1
        border.color: view.pal.border
        implicitHeight: cardColumn.implicitHeight + 24
        default property alias rows: cardColumn.data
        ColumnLayout {
            id: cardColumn
            x: 16
            y: 12
            width: parent.width - 32
            spacing: 10
        }
    }
    component Caption: Text {
        textFormat: Text.PlainText
        font: theme.captionFont
        color: view.pal.cardTextSecondary
    }

    // ---- Top bar
    Rectangle {
        id: topBar
        anchors.left: parent.left
        anchors.right: parent.right
        height: 56
        color: view.pal.background
        z: 2
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 16
            anchors.rightMargin: 16
            spacing: 8
            TextButton {
                objectName: "modernQuickGroupEditorCancel"
                text: qsTr("Cancel")
                pal: view.pal
                onClicked: view.editor.cancel()
            }
            Text {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                text: view.editor.creating ? qsTr("New group") : qsTr("Edit group")
                font: theme.bodyStrongFont
                color: view.pal.textSecondary
                elide: Text.ElideRight
            }
            TextButton {
                objectName: "modernQuickGroupEditorSave"
                text: qsTr("Save")
                iconName: "check"
                primary: true
                pal: view.pal
                onClicked: view.save()
            }
        }
        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: 1
            color: view.pal.border
            opacity: flick.contentY > 4 ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: 120 } }
        }
    }

    Flickable {
        id: flick
        anchors.top: topBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        contentHeight: content.implicitHeight + 64
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

        ColumnLayout {
            id: content
            x: Math.max(24, (flick.width - width) / 2)
            y: 20
            width: Math.min(flick.width - 48, 640)
            spacing: 14

            // ---- Header: icon and name
            RowLayout {
                Layout.fillWidth: true
                Layout.bottomMargin: 4
                spacing: 16
                Rectangle {
                    Layout.preferredWidth: 56
                    Layout.preferredHeight: 56
                    radius: theme.radiusLg + 4
                    color: Qt.rgba(view.pal.accent.r, view.pal.accent.g, view.pal.accent.b, view.pal.dark ? 0.20 : 0.12)
                    Image {
                        anchors.centerIn: parent
                        width: 30
                        height: 30
                        sourceSize: Qt.size(30 * Screen.devicePixelRatio, 30 * Screen.devicePixelRatio)
                        source: view.iconUuid.length > 0 ? view.editor.icons.customSource(view.iconUuid)
                                                         : view.editor.icons.builtinSource(view.iconNumber)
                    }
                    TapHandler { onTapped: iconSection.expanded = true }
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    PlainInput {
                        id: nameInput
                        objectName: "modernQuickGroupEditorName"
                        Layout.fillWidth: true
                        pal: view.pal
                        font: theme.headlineFont
                        placeholderText: qsTr("Group name")
                        Accessible.name: qsTr("Group name")
                        onTextEdited: view.markEdited()
                    }
                    // Allowed, but easy to do by mistake
                    Row {
                        objectName: "modernQuickGroupEditorNameTaken"
                        spacing: 6
                        visible: view.editor.nameTaken(nameInput.text)
                        ModernIcon { anchors.verticalCenter: parent.verticalCenter; name: "alert-triangle"; size: 12; color: view.pal.warning }
                        Text {
                            textFormat: Text.PlainText
                            text: view.editor.parentName.length > 0
                                  ? qsTr("There is already a group with this name in %1.").arg(view.editor.parentName)
                                  : qsTr("There is already a group with this name here.")
                            font: theme.captionFont
                            color: view.pal.textSecondary
                        }
                    }
                    Row {
                        spacing: 6
                        visible: view.editor.parentName.length > 0
                        ModernIcon { anchors.verticalCenter: parent.verticalCenter; name: "folder"; size: 12; color: view.pal.textTertiary }
                        Text {
                            textFormat: Text.PlainText
                            text: view.editor.creating ? qsTr("In %1").arg(view.editor.parentName) : view.editor.parentName
                            font: theme.captionFont
                            color: view.pal.textTertiary
                        }
                        Text {
                            textFormat: Text.PlainText
                            visible: !view.editor.creating
                            text: "·  " + qsTr("%n entries", "", view.editor.entryCount)
                            font: theme.captionFont
                            color: view.pal.textTertiary
                        }
                    }
                }
            }

            Text {
                textFormat: Text.PlainText
                objectName: "modernQuickGroupEditorError"
                Layout.fillWidth: true
                visible: view.editor.error.length > 0
                text: view.editor.error
                font: theme.bodyFont
                color: view.pal.error
                wrapMode: Text.WordWrap
            }

            // ---- Notes
            Card {
                Caption { text: qsTr("Notes"); color: notesInput.activeFocus ? view.pal.accent : view.pal.cardTextSecondary }
                TextArea {
                    id: notesInput
                    cursorDelegate: Item {}
                    InputCursor { input: notesInput }
                    objectName: "modernQuickGroupEditorNotes"
                    Layout.fillWidth: true
                    padding: 0
                    leftPadding: 0
                    rightPadding: 0
                    wrapMode: TextEdit.Wrap
                    selectByMouse: true
                    font: theme.bodyFont
                    color: view.pal.cardText
                    placeholderText: qsTr("Add a note")
                    placeholderTextColor: view.pal.textTertiary
                    background: null
                    Accessible.name: qsTr("Notes")
                    onTextChanged: if (activeFocus) view.markEdited()
                }
            }

            // ---- Expiry
            Card {
                RowLayout {
                    Layout.fillWidth: true
                    ModernIcon { name: "calendar"; size: 18; color: view.pal.textSecondary }
                    Text { textFormat: Text.PlainText; Layout.fillWidth: true; leftPadding: 8; text: qsTr("Expires"); font: theme.bodyFont; color: view.pal.cardText }
                    Toggle { id: expiresToggle; objectName: "modernQuickGroupEditorExpires"; text: qsTr("Expires"); pal: view.pal; onToggled: view.markEdited() }
                }
                PlainInput {
                    id: expiryInput
                    objectName: "modernQuickGroupEditorExpiry"
                    visible: expiresToggle.checked
                    Layout.preferredWidth: 120
                    pal: view.pal
                    font: theme.monoFont
                    placeholderText: "YYYY-MM-DD"
                    inputMask: "9999-99-99"
                    Accessible.name: qsTr("Expiry date")
                    onTextEdited: view.markEdited()
                }
            }

            // ---- Behavior
            Card {
                objectName: "modernQuickGroupEditorBehavior"
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        Text { textFormat: Text.PlainText; text: qsTr("Search"); font: theme.bodyFont; color: view.pal.cardText }
                        Caption { Layout.fillWidth: true; text: qsTr("Include this group's entries in searches"); wrapMode: Text.WordWrap }
                    }
                    Segmented {
                        id: searchControl
                        objectName: "modernQuickGroupEditorSearch"
                        pal: view.pal
                        options: view.triOptions(view.editor.inheritedSearching)
                        onActivated: (v) => { value = v; view.markEdited() }
                    }
                }
                Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: view.pal.border }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        Text { textFormat: Text.PlainText; text: qsTr("Auto-Type"); font: theme.bodyFont; color: view.pal.cardText }
                        Caption { Layout.fillWidth: true; text: qsTr("Allow Auto-Type for this group's entries"); wrapMode: Text.WordWrap }
                    }
                    Segmented {
                        id: autoTypeControl
                        objectName: "modernQuickGroupEditorAutoType"
                        pal: view.pal
                        options: view.triOptions(view.editor.inheritedAutoType)
                        onActivated: (v) => { value = v; view.markEdited() }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Text { textFormat: Text.PlainText; Layout.fillWidth: true; text: qsTr("Default Auto-Type sequence"); font: theme.bodyFont; color: view.pal.cardText }
                    Caption { text: customSequenceToggle.checked ? qsTr("Custom") : qsTr("Inherited") }
                    Toggle { id: customSequenceToggle; objectName: "modernQuickGroupEditorCustomSequence"; text: qsTr("Use a custom default sequence"); pal: view.pal; onToggled: view.markEdited() }
                }
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 36
                    radius: theme.radiusMd
                    color: view.pal.background
                    border.width: 1
                    border.color: sequenceInput.activeFocus ? view.pal.accent : view.pal.border
                    PlainInput {
                        id: sequenceInput
                        objectName: "modernQuickGroupEditorSequence"
                        anchors.fill: parent
                        anchors.leftMargin: 10
                        anchors.rightMargin: 10
                        pal: view.pal
                        font: theme.monoFont
                        readOnly: !customSequenceToggle.checked
                        opacity: customSequenceToggle.checked ? 1 : 0.6
                        Accessible.name: qsTr("Default Auto-Type sequence")
                        onTextEdited: view.markEdited()
                    }
                }
            }

            // ---- Icon
            Section {
                id: iconSection
                objectName: "modernQuickGroupEditorIconSection"
                pal: view.pal
                iconName: "image"
                title: qsTr("Icon")
                summary: view.iconUuid.length > 0 ? qsTr("Custom icon") : qsTr("Standard icon %1").arg(view.iconNumber)
                IconPicker {
                    Layout.fillWidth: true
                    pal: view.pal
                    library: view.editor.icons
                    iconNumber: view.iconNumber
                    iconUuid: view.iconUuid
                    onPicked: (number, uuid) => { view.iconNumber = number; view.iconUuid = uuid; view.markEdited() }
                }
                // Color of the dot next to the group's name in the sidebar
                RowLayout {
                    objectName: "modernQuickGroupEditorColor"
                    Layout.fillWidth: true
                    spacing: 8
                    Text { textFormat: Text.PlainText; Layout.fillWidth: true; text: qsTr("Color in the sidebar"); font: theme.bodyFont; color: view.pal.cardText }
                    Rectangle {
                        width: 22
                        height: 22
                        radius: 11
                        color: view.groupColor.length > 0 ? view.groupColor : "transparent"
                        border.width: 1
                        border.color: view.pal.border
                        Text { textFormat: Text.PlainText; anchors.centerIn: parent; visible: view.groupColor.length === 0; text: "–"; font: theme.captionFont; color: view.pal.cardTextSecondary }
                    }
                    TextButton {
                        text: qsTr("Choose…")
                        pal: view.pal
                        onClicked: view.groupColor = view.editor.pickColor(view.groupColor)
                    }
                    IconButton {
                        visible: view.groupColor.length > 0
                        iconName: "trash"
                        iconSize: 15
                        text: qsTr("Clear color")
                        pal: view.pal
                        onClicked: { view.groupColor = ""; view.markEdited() }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Layout.bottomMargin: 4
                    visible: !view.editor.creating && (view.editor.entryCount > 0 || view.editor.groupCount > 0)
                    Text { textFormat: Text.PlainText; Layout.fillWidth: true; text: qsTr("Also apply to"); font: theme.bodyFont; color: view.pal.cardText }
                    Segmented {
                        objectName: "modernQuickGroupEditorApplyIcon"
                        pal: view.pal
                        value: view.applyIconTo
                        options: [{ value: "none", label: qsTr("Nothing") }, { value: "groups", label: qsTr("Subgroups") },
                                  { value: "entries", label: qsTr("Entries") }, { value: "all", label: qsTr("All") }]
                        onActivated: (v) => { view.applyIconTo = v; view.markEdited() }
                    }
                }
            }

            // ---- Browser integration
            Section {
                objectName: "modernQuickGroupEditorBrowser"
                visible: view.editor.browserOptions.length > 0
                pal: view.pal
                iconName: "globe"
                title: qsTr("Browser Integration")
                summary: qsTr("Applies to all entries in this group")
                Repeater {
                    id: browserRepeater
                    model: view.editor.browserOptions
                    delegate: ColumnLayout {
                        required property var modelData
                        readonly property string optionKey: modelData.key
                        property int value: modelData.value
                        Layout.fillWidth: true
                        Layout.bottomMargin: 4
                        spacing: 4
                        Text { textFormat: Text.PlainText; Layout.fillWidth: true; text: modelData.label; font: theme.bodyFont; color: view.pal.cardText; wrapMode: Text.WordWrap }
                        Segmented {
                            pal: view.pal
                            value: String(parent.value)
                            options: view.triOptions(modelData.inherited)
                            onActivated: (v) => { parent.value = Number(v); view.markEdited() }
                        }
                    }
                }
            }

            // ---- Properties and plugin data
            Section {
                objectName: "modernQuickGroupEditorProperties"
                visible: !view.editor.creating
                pal: view.pal
                iconName: "sliders"
                title: qsTr("Properties")
                summary: view.editor.customData.length > 0 ? qsTr("%n plugin value(s)", "", view.editor.customData.length) : ""
                Repeater {
                    model: [{ label: qsTr("UUID"), value: view.editor.uuid, mono: true },
                            { label: qsTr("Created"), value: view.editor.created, mono: false },
                            { label: qsTr("Modified"), value: view.editor.lastModified, mono: false }]
                    delegate: RowLayout {
                        required property var modelData
                        Layout.fillWidth: true
                        spacing: 12
                        Text { textFormat: Text.PlainText; Layout.preferredWidth: 96; text: modelData.label; font: theme.captionFont; color: view.pal.cardTextSecondary }
                        TextEdit {
                            Layout.fillWidth: true
                            readOnly: true
                            selectByMouse: true
                            wrapMode: TextEdit.WrapAnywhere
                            text: modelData.value
                            font: modelData.mono ? theme.monoFont : theme.bodyFont
                            color: view.pal.cardText
                            Accessible.name: modelData.label
                        }
                    }
                }
                Caption { visible: view.editor.customData.length > 0; text: qsTr("Plugin data"); topPadding: 6 }
                Repeater {
                    model: view.editor.customData
                    delegate: RowLayout {
                        objectName: "modernQuickGroupEditorPluginData"
                        required property var modelData
                        Layout.fillWidth: true
                        Column {
                            Layout.fillWidth: true
                            Text { textFormat: Text.PlainText; width: parent.width; text: modelData.key; font: theme.bodyFont; color: view.pal.cardText; elide: Text.ElideMiddle }
                            Text { textFormat: Text.PlainText; width: parent.width; text: modelData.value; font: theme.captionFont; color: view.pal.cardTextSecondary; elide: Text.ElideRight }
                        }
                        IconButton {
                            iconName: "trash"
                            iconSize: 15
                            text: qsTr("Delete %1").arg(modelData.key)
                            pal: view.pal
                            onClicked: view.editor.removeCustomData(modelData.key)
                        }
                    }
                }
            }

            // KeeShare stays on the standard editor page (only in builds with KeeShare)
            AbstractButton {
                id: moreButton
                objectName: "modernQuickGroupEditorMore"
                visible: view.editor.keeShareAvailable
                hoverEnabled: true
                text: qsTr("KeeShare…")
                Accessible.name: text
                onClicked: view.editor.moreOptions(view.form())
                background: Item {}
                contentItem: Text {
                    textFormat: Text.PlainText
                    text: moreButton.text
                    font: theme.bodyFont
                    color: view.pal.accent
                    opacity: moreButton.hovered ? 1 : 0.85
                }
            }
        }
    }
}
