// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickBridge for the contract.

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Entry editor in the details column, in the style of 1Password / Proton Pass: a large title, grouped cards
// of labeled rows, generator and strength meter on the password, custom fields added in place.
//
// Secrets (password, protected field values) only live in their PlainInput: QuickEntryEditor fills them and
// reads them back in C++ (fillPassword/fillField/save). They are never copied into other properties.
Rectangle {
    id: view
    objectName: "modernQuickEditor"
    required property var editor
    readonly property var pal: theme.details
    property int quality: -1
    property int iconNumber: 0
    property string iconUuid: ""
    property string fgColor: ""
    property string bgColor: ""
    // One-time password editing state
    property bool totpEditing: false
    property bool totpChanged: false
    property bool totpRemoved: false
    property bool totpRevealed: false
    // Public SSH key information {fingerprint, comment, publicKey, encrypted}
    property var sshInfo: ({})
    color: pal.background

    function markEdited() { editor.modified = true }

    function form() {
        const fields = []
        for (let i = 0; i < fieldRepeater.count; ++i) {
            const row = fieldRepeater.itemAt(i)
            if (row)
                fields.push({ name: row.fieldName, protected: row.isProtected, input: row.valueInput })
        }
        return {
            title: titleInput.text,
            username: usernameRow.input.text,
            url: urlRow.input.text,
            notes: notesInput.text,
            tags: tagEditor.tags,
            expires: expiresToggle.checked,
            expiry: expiryInput.text,
            password: passwordRow.input,
            fields: fields,
            iconNumber: iconNumber,
            iconUuid: iconUuid,
            autoTypeEnabled: autoTypeToggle.checked,
            customSequence: customSequenceToggle.checked,
            sequence: sequenceInput.text,
            associations: associationList(),
            browser: browserValues(),
            excludeFromReports: excludeToggle.checked,
            foregroundColor: fgColor,
            backgroundColor: bgColor,
            totp: { changed: totpChanged, input: totpSecret, type: totpType.value, digits: totpDigits.value,
                    step: totpStep.value, algorithm: parseInt(totpAlgorithm.value) },
            ssh: sshForm()
        }
    }
    function sshForm() {
        return {
            addAtOpen: sshAddAtOpen.checked, removeAtClose: sshRemoveAtClose.checked, confirm: sshConfirm.checked,
            useLifetime: sshUseLifetime.checked, lifetime: sshLifetime.value, type: sshType.value,
            attachment: sshAttachment.currentText, file: sshFile.text
        }
    }
    function loadSsh() {
        const ssh = editor.sshSettings
        sshAddAtOpen.checked = ssh.addAtOpen === true
        sshRemoveAtClose.checked = ssh.removeAtClose === true
        sshConfirm.checked = ssh.confirm === true
        sshUseLifetime.checked = ssh.useLifetime === true
        sshLifetime.value = ssh.lifetime !== undefined ? ssh.lifetime : 600
        sshType.value = ssh.type === "attachment" ? "attachment" : "file"
        sshFile.text = ssh.file || ""
        Qt.callLater(() => sshAttachment.currentIndex = Math.max(0, sshAttachment.find(ssh.attachment || "")))
        if (sshSection.expanded)
            Qt.callLater(() => refreshSshKey(false))
    }
    function sshEdited() {
        markEdited()
        if (sshSection.expanded)
            Qt.callLater(() => refreshSshKey(false))
    }
    function refreshSshKey(decrypt) {
        sshInfo = editor.sshKeyInfo(sshForm(), usernameRow.input.text, passwordRow.input, decrypt)
    }
    function loadTotp() {
        totpType.value = editor.totpType
        totpDigits.value = editor.totpDigits
        totpStep.value = editor.totpStep
        totpAlgorithm.value = String(editor.totpAlgorithm)
    }
    function startTotpEdit() {
        totpEditing = true
        if (editor.hasTotp && !totpRemoved)
            editor.fillTotpSecret(totpSecret)
        totpRemoved = false
        totpSecret.forceActiveFocus()
    }
    function associationList() {
        const list = []
        for (let i = 0; i < assocRepeater.count; ++i) {
            const row = assocRepeater.itemAt(i)
            if (row)
                list.push({ window: row.windowText, sequence: row.sequenceText })
        }
        return list
    }
    function browserValues() {
        const values = {}
        for (let i = 0; i < browserRepeater.count; ++i) {
            const row = browserRepeater.itemAt(i)
            if (row && row.optionEnabled)
                values[row.optionKey] = row.checked
        }
        return values
    }
    function save() { return editor.save(form()) }
    function updateQuality() { quality = editor.passwordQuality(passwordRow.input) }
    function addField() {
        fieldModel.append({ name: "", isProtected: false, source: -1 })
        markEdited()
    }
    function setExpiry(months) {
        const d = new Date()
        d.setMonth(d.getMonth() + months)
        expiryInput.text = Qt.formatDate(d, "yyyy-MM-dd")
        expiresToggle.checked = true
        markEdited()
    }

    Component.onCompleted: {
        titleInput.text = editor.title
        usernameRow.input.text = editor.username
        urlRow.input.text = editor.url
        notesInput.text = editor.notes
        tagEditor.tags = editor.tags
        expiresToggle.checked = editor.expires
        expiryInput.text = editor.expiry
        editor.fillPassword(passwordRow.input)
        const fields = editor.fields
        for (let i = 0; i < fields.length; ++i)
            fieldModel.append({ name: fields[i].name, isProtected: fields[i].protected, source: i })
        iconNumber = editor.iconNumber
        iconUuid = editor.iconUuid
        autoTypeToggle.checked = editor.autoTypeEnabled
        customSequenceToggle.checked = editor.customSequence
        sequenceInput.text = editor.sequence
        const associations = editor.associations
        for (let j = 0; j < associations.length; ++j)
            assocModel.append({ window: associations[j].window, sequence: associations[j].sequence })
        excludeToggle.checked = editor.excludeFromReports
        fgColor = editor.foregroundColor
        bgColor = editor.backgroundColor
        loadTotp()
        loadSsh()
        updateQuality()
        titleInput.forceActiveFocus()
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

    Connections {
        target: view.editor
        function onPasswordGenerated() { view.updateQuality() }
        function onSshSettingsChanged() { view.loadSsh() }
    }

    ListModel { id: fieldModel }
    ListModel { id: assocModel }

    component SwitchRow: RowLayout {
        id: switchRow
        property alias text: switchLabel.text
        property alias checked: switchToggle.checked
        signal toggled()
        Layout.fillWidth: true
        Text { id: switchLabel; Layout.fillWidth: true; font: theme.bodyFont; color: view.pal.cardText; wrapMode: Text.WordWrap }
        Toggle {
            id: switchToggle
            text: switchLabel.text
            pal: view.pal
            onToggled: { view.markEdited(); switchRow.toggled() }
        }
    }

    component BoxInput: Rectangle {
        implicitHeight: 34
        radius: theme.radiusMd
        color: view.pal.background
        border.width: 1
        border.color: view.pal.border
    }

    component InfoRow: RowLayout {
        property string label
        property string value
        property bool mono: false
        Layout.fillWidth: true
        spacing: 12
        Text { Layout.preferredWidth: 96; Layout.alignment: Qt.AlignTop; text: parent.label; font: theme.captionFont; color: view.pal.cardTextSecondary }
        TextEdit {
            Layout.fillWidth: true
            readOnly: true
            selectByMouse: true
            wrapMode: TextEdit.WrapAnywhere
            text: parent.value
            font: parent.mono ? theme.monoFont : theme.bodyFont
            color: view.pal.cardText
            Accessible.name: parent.label
        }
    }

    // Numeric input in the style of the other editor inputs (from..to; value is an int)
    component NumberBox: Rectangle {
        id: numberBox
        property string label
        property int from: 0
        property int to: 100
        property int value: 0
        signal edited()
        implicitWidth: 120
        implicitHeight: 34
        radius: theme.radiusMd
        color: view.pal.background
        border.width: 1
        border.color: numberInput.activeFocus ? view.pal.accent : view.pal.border
        onValueChanged: if (!numberInput.activeFocus) numberInput.text = String(value)
        Component.onCompleted: numberInput.text = String(value)
        PlainInput {
            id: numberInput
            anchors.fill: parent
            anchors.leftMargin: 10
            anchors.rightMargin: 10
            pal: view.pal
            font: theme.monoFont
            validator: IntValidator { bottom: numberBox.from; top: numberBox.to }
            Accessible.name: numberBox.label
            onTextEdited: {
                const v = parseInt(text)
                if (!isNaN(v)) {
                    numberBox.value = Math.max(numberBox.from, Math.min(numberBox.to, v))
                    view.markEdited()
                    numberBox.edited()
                }
            }
            onEditingFinished: text = String(numberBox.value)
        }
    }

    // Drop-down in the style of the other editor inputs
    component Dropdown: ComboBox {
        id: dropdown
        implicitHeight: 34
        font: theme.bodyFont
        background: Rectangle {
            radius: theme.radiusMd
            color: dropdown.hovered ? view.pal.surfaceHover : view.pal.background
            border.width: 1
            border.color: dropdown.activeFocus ? view.pal.accent : view.pal.border
        }
        contentItem: Text {
            leftPadding: 10
            rightPadding: 28
            verticalAlignment: Text.AlignVCenter
            text: dropdown.displayText.length > 0 ? dropdown.displayText : qsTr("None")
            font: dropdown.font
            color: dropdown.displayText.length > 0 ? view.pal.cardText : view.pal.textTertiary
            elide: Text.ElideMiddle
        }
        indicator: ModernIcon {
            x: dropdown.width - width - 10
            anchors.verticalCenter: parent.verticalCenter
            name: "sort"
            size: 14
            color: view.pal.textSecondary
        }
        delegate: ItemDelegate {
            id: option
            required property var modelData
            required property int index
            width: ListView.view ? ListView.view.width : dropdown.width
            height: 30
            highlighted: dropdown.highlightedIndex === index
            contentItem: Text {
                text: option.modelData.length > 0 ? option.modelData : qsTr("None")
                font: theme.bodyFont
                color: option.modelData.length > 0 ? view.pal.cardText : view.pal.textTertiary
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideMiddle
            }
            background: Rectangle {
                radius: theme.radiusSm
                color: option.highlighted ? view.pal.surfaceHover : "transparent"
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
                color: view.pal.surface
                border.width: 1
                border.color: view.pal.border
            }
        }
    }

    component ColorRow: RowLayout {
        id: colorRow
        property string label
        property string color
        signal picked(string color)
        Layout.fillWidth: true
        Text { Layout.fillWidth: true; text: colorRow.label; font: theme.bodyFont; color: view.pal.cardText }
        Rectangle {
            width: 22
            height: 22
            radius: 11
            color: colorRow.color.length > 0 ? colorRow.color : "transparent"
            border.width: 1
            border.color: view.pal.border
            Text { anchors.centerIn: parent; visible: colorRow.color.length === 0; text: "–"; font: theme.captionFont; color: view.pal.cardTextSecondary }
        }
        TextButton {
            text: qsTr("Choose…")
            pal: view.pal
            onClicked: {
                const c = view.editor.pickColor(colorRow.color)
                if (c !== colorRow.color) colorRow.picked(c)
            }
        }
        RowAction {
            visible: colorRow.color.length > 0
            iconName: "trash"
            text: qsTr("Clear %1").arg(colorRow.label)
            onClicked: { colorRow.picked(""); view.markEdited() }
        }
    }

    component RowAction: IconButton {
        pal: view.pal
        iconSize: 15
    }

    component Card: Rectangle {
        Layout.fillWidth: true
        radius: theme.radiusLg + 2
        color: view.pal.surface
        border.width: 1
        border.color: view.pal.border
        implicitHeight: cardColumn.implicitHeight
        default property alias rows: cardColumn.data
        ColumnLayout {
            id: cardColumn
            anchors.left: parent.left
            anchors.right: parent.right
            spacing: 0
        }
    }

    // ---- Top bar: Cancel | title | Save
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
                objectName: "modernQuickEditorCancel"
                text: qsTr("Cancel")
                pal: view.pal
                onClicked: view.editor.cancel()
            }
            Text {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                text: view.editor.creating ? qsTr("New entry") : qsTr("Edit entry")
                font: theme.bodyStrongFont
                color: view.pal.textSecondary
                elide: Text.ElideRight
            }
            TextButton {
                objectName: "modernQuickEditorSave"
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
        objectName: "modernQuickEditorFlick"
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

            // ---- Restoring an older version
            Rectangle {
                objectName: "modernQuickEditorRestored"
                Layout.fillWidth: true
                visible: view.editor.restoredFrom.length > 0
                radius: theme.radiusMd
                color: view.pal.warningSurface
                implicitHeight: restoredText.implicitHeight + 18
                Text {
                    id: restoredText
                    x: 14
                    width: parent.width - 28
                    anchors.verticalCenter: parent.verticalCenter
                    wrapMode: Text.WordWrap
                    text: qsTr("Showing the version from %1. Save to restore it.").arg(view.editor.restoredFrom)
                    font: theme.captionFont
                    color: view.pal.warning
                }
            }

            // ---- Header: avatar and big title
            RowLayout {
                Layout.fillWidth: true
                Layout.bottomMargin: 4
                spacing: 16
                Rectangle {
                    Layout.preferredWidth: 56
                    Layout.preferredHeight: 56
                    radius: theme.radiusLg + 4
                    color: Qt.rgba(view.pal.accent.r, view.pal.accent.g, view.pal.accent.b, view.pal.dark ? 0.20 : 0.12)
                    TapHandler {
                        onTapped: {
                            iconSection.expanded = true
                            Qt.callLater(() => flick.contentY = Math.max(0, iconSection.y - 20))
                        }
                    }
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    Image {
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        anchors.margins: -4
                        width: 22
                        height: 22
                        sourceSize: Qt.size(22 * Screen.devicePixelRatio, 22 * Screen.devicePixelRatio)
                        source: view.iconUuid.length > 0 ? view.editor.icons.customSource(view.iconUuid)
                                                         : view.editor.icons.builtinSource(view.iconNumber)
                    }
                    Text {
                        anchors.centerIn: parent
                        text: {
                            const t = titleInput.text.trim()
                            return t.length > 0 ? String.fromCodePoint(t.codePointAt(0)).toUpperCase() : "+"
                        }
                        font.pixelSize: 24
                        font.weight: Font.DemiBold
                        color: view.pal.accent
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    PlainInput {
                        id: titleInput
                        objectName: "modernQuickEditorTitle"
                        Layout.fillWidth: true
                        pal: view.pal
                        font: theme.headlineFont
                        placeholderText: qsTr("Title")
                        Accessible.name: qsTr("Title")
                        onTextEdited: view.markEdited()
                    }
                    Row {
                        spacing: 5
                        ModernIcon { anchors.verticalCenter: parent.verticalCenter; name: "folder"; size: 12; color: view.pal.textSecondary }
                        Text {
                            text: view.editor.groupName
                            font: theme.captionFont
                            color: view.pal.textSecondary
                        }
                    }
                }
            }

            // ---- Error
            Rectangle {
                Layout.fillWidth: true
                visible: view.editor.error.length > 0
                radius: theme.radiusMd
                color: view.pal.errorSurface
                implicitHeight: errorText.implicitHeight + 18
                Text {
                    id: errorText
                    objectName: "modernQuickEditorError"
                    anchors.verticalCenter: parent.verticalCenter
                    x: 14
                    width: parent.width - 28
                    text: view.editor.error
                    font: theme.bodyFont
                    color: view.pal.error
                    wrapMode: Text.WordWrap
                }
            }

            // ---- Login
            Card {
                EditRow {
                    id: usernameRow
                    objectName: "modernQuickEditorUsername"
                    iconName: "user"
                    label: qsTr("Username")
                    placeholder: qsTr("name@example.com")
                    pal: view.pal
                    onEdited: view.markEdited()
                }
                EditRow {
                    id: passwordRow
                    objectName: "modernQuickEditorPassword"
                    iconName: "key"
                    label: qsTr("Password")
                    secret: true
                    divider: false
                    pal: view.pal
                    onEdited: { view.markEdited(); view.updateQuality() }
                    actions: [
                        IconButton {
                            iconName: passwordRow.revealed ? "eye-off" : "eye"
                            text: passwordRow.revealed ? qsTr("Hide password") : qsTr("Show password")
                            pal: view.pal
                            onClicked: passwordRow.revealed = !passwordRow.revealed
                        },
                        IconButton {
                            objectName: "modernQuickEditorGenerate"
                            iconName: "dice"
                            text: qsTr("Generate password")
                            pal: view.pal
                            onClicked: view.editor.generatePassword(passwordRow.input)
                        }
                    ]
                    // Strength meter (quality only; computed in C++ from the input)
                    below: [
                        Row {
                            visible: view.quality >= 0
                            spacing: 8
                            topPadding: 6
                            Row {
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: 3
                                Repeater {
                                    model: 4
                                    delegate: Rectangle {
                                        required property int index
                                        width: 28
                                        height: 4
                                        radius: 2
                                        color: index < Math.max(1, view.quality) ? strengthLabel.color : view.pal.border
                                        Behavior on color { ColorAnimation { duration: 150 } }
                                    }
                                }
                            }
                            Text {
                                id: strengthLabel
                                objectName: "modernQuickEditorStrength"
                                anchors.verticalCenter: parent.verticalCenter
                                font: theme.captionFont
                                text: [qsTr("Bad"), qsTr("Poor"), qsTr("Weak"), qsTr("Good"), qsTr("Excellent")][Math.max(0, view.quality)]
                                color: view.quality <= 1 ? view.pal.error : view.quality === 2 ? view.pal.warning : view.pal.success
                            }
                        }
                    ]
                }
            }

            // ---- Website
            Card {
                EditRow {
                    id: urlRow
                    objectName: "modernQuickEditorUrl"
                    iconName: "globe"
                    label: qsTr("Website")
                    placeholder: "https://"
                    divider: false
                    pal: view.pal
                    onEdited: view.markEdited()
                }
            }

            // ---- Custom fields
            Card {
                objectName: "modernQuickEditorFields"
                Repeater {
                    id: fieldRepeater
                    model: fieldModel
                    delegate: Item {
                        id: fieldRow
                        objectName: "modernQuickEditorField"
                        required property int index
                        required property string name
                        required property bool isProtected
                        required property int source
                        readonly property string fieldName: nameInput.text
                        readonly property alias valueInput: valueInput
                        property bool revealed: false

                        Layout.fillWidth: true
                        implicitHeight: 64

                        Component.onCompleted: {
                            nameInput.text = name
                            if (source >= 0)
                                view.editor.fillField(source, valueInput)
                            else
                                nameInput.forceActiveFocus() // a field just added with "Add field"
                        }

                        ModernIcon {
                            x: 16
                            y: 22
                            name: fieldRow.isProtected ? "lock" : "sliders"
                            size: 18
                            color: nameInput.activeFocus || valueInput.activeFocus ? view.pal.accent : view.pal.textSecondary
                        }
                        Column {
                            anchors.left: parent.left
                            anchors.leftMargin: 48
                            anchors.right: fieldActions.left
                            anchors.rightMargin: 8
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 2
                            PlainInput {
                                id: nameInput
                                objectName: "modernQuickFieldName"
                                width: parent.width
                                pal: view.pal
                                font: theme.captionFont
                                color: activeFocus ? view.pal.accent : view.pal.textSecondary
                                placeholderText: qsTr("Field name")
                                Accessible.name: qsTr("Field name")
                                onTextEdited: view.markEdited()
                            }
                            PlainInput {
                                id: valueInput
                                objectName: "modernQuickFieldValue"
                                width: parent.width
                                pal: view.pal
                                secret: fieldRow.isProtected
                                revealed: fieldRow.revealed
                                placeholderText: qsTr("Value")
                                Accessible.name: nameInput.text.length > 0 ? nameInput.text : qsTr("Field value")
                                onTextEdited: view.markEdited()
                            }
                        }
                        Row {
                            id: fieldActions
                            anchors.right: parent.right
                            anchors.rightMargin: 10
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 2
                            IconButton {
                                visible: fieldRow.isProtected
                                iconName: fieldRow.revealed ? "eye-off" : "eye"
                                text: fieldRow.revealed ? qsTr("Hide value") : qsTr("Show value")
                                pal: view.pal
                                onClicked: fieldRow.revealed = !fieldRow.revealed
                            }
                            IconButton {
                                iconName: "lock"
                                text: fieldRow.isProtected ? qsTr("Stop protecting value") : qsTr("Protect value")
                                pal: view.pal
                                opacity: fieldRow.isProtected ? 1 : 0.55
                                onClicked: {
                                    fieldModel.setProperty(fieldRow.index, "isProtected", !fieldRow.isProtected)
                                    view.markEdited()
                                }
                            }
                            IconButton {
                                iconName: "trash"
                                text: qsTr("Remove field")
                                pal: view.pal
                                onClicked: { fieldModel.remove(fieldRow.index); view.markEdited() }
                            }
                        }
                        Rectangle {
                            anchors.bottom: parent.bottom
                            anchors.left: parent.left
                            anchors.leftMargin: 48
                            anchors.right: parent.right
                            height: 1
                            color: view.pal.border
                        }
                    }
                }
                AbstractButton {
                    id: addFieldButton
                    objectName: "modernQuickEditorAddField"
                    Layout.fillWidth: true
                    implicitHeight: 48
                    hoverEnabled: true
                    text: qsTr("Add field")
                    Accessible.name: text
                    onClicked: view.addField()
                    background: Rectangle {
                        radius: theme.radiusLg
                        color: addFieldButton.hovered ? view.pal.surfaceHover : "transparent"
                        border.width: addFieldButton.visualFocus ? 2 : 0
                        border.color: view.pal.focusRing
                    }
                    contentItem: Row {
                        leftPadding: 16
                        spacing: 14
                        ModernIcon { anchors.verticalCenter: parent.verticalCenter; name: "plus"; size: 18; color: view.pal.accent }
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: addFieldButton.text
                            font: theme.bodyStrongFont
                            color: view.pal.accent
                        }
                    }
                }
            }

            // ---- Notes
            Card {
                Item {
                    Layout.fillWidth: true
                    implicitHeight: notesColumn.implicitHeight + 24
                    ModernIcon {
                        x: 16
                        y: 21
                        name: "note"
                        size: 18
                        color: notesInput.activeFocus ? view.pal.accent : view.pal.textSecondary
                    }
                    Column {
                        id: notesColumn
                        anchors.left: parent.left
                        anchors.leftMargin: 48
                        anchors.right: parent.right
                        anchors.rightMargin: 16
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 4
                        Text {
                            text: qsTr("Notes")
                            font: theme.captionFont
                            color: notesInput.activeFocus ? view.pal.accent : view.pal.textSecondary
                        }
                        TextArea {
                            id: notesInput
                            objectName: "modernQuickEditorNotes"
                            width: parent.width
                            padding: 0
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
                }
            }

            // ---- Tags
            Card {
                Item {
                    Layout.fillWidth: true
                    implicitHeight: tagColumn.implicitHeight + 24
                    ModernIcon { x: 16; y: 21; name: "tag"; size: 18; color: view.pal.textSecondary }
                    Column {
                        id: tagColumn
                        anchors.left: parent.left
                        anchors.leftMargin: 48
                        anchors.right: parent.right
                        anchors.rightMargin: 16
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 6
                        Text { text: qsTr("Tags"); font: theme.captionFont; color: view.pal.textSecondary }
                        TagEditor {
                            id: tagEditor
                            width: parent.width
                            pal: view.pal
                            knownTags: view.editor.knownTags
                            onEdited: view.markEdited()
                        }
                    }
                }
            }

            // ---- Expiry
            Card {
                Item {
                    Layout.fillWidth: true
                    implicitHeight: expiryColumn.implicitHeight + 24
                    ModernIcon { x: 16; y: 21; name: "calendar"; size: 18; color: view.pal.textSecondary }
                    Column {
                        id: expiryColumn
                        anchors.left: parent.left
                        anchors.leftMargin: 48
                        anchors.right: parent.right
                        anchors.rightMargin: 16
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 8
                        RowLayout {
                            width: parent.width
                            Text {
                                Layout.fillWidth: true
                                text: qsTr("Expires")
                                font: theme.bodyFont
                                color: view.pal.cardText
                            }
                            Toggle {
                                id: expiresToggle
                                objectName: "modernQuickEditorExpires"
                                text: qsTr("Expires")
                                pal: view.pal
                                onToggled: view.markEdited()
                            }
                        }
                        Flow {
                            width: parent.width
                            spacing: 6
                            visible: expiresToggle.checked
                            PlainInput {
                                id: expiryInput
                                objectName: "modernQuickEditorExpiry"
                                width: 110
                                height: 28
                                pal: view.pal
                                font: theme.monoFont
                                placeholderText: "YYYY-MM-DD"
                                inputMask: "9999-99-99"
                                Accessible.name: qsTr("Expiry date")
                                onTextEdited: view.markEdited()
                            }
                            Repeater {
                                model: [{ label: qsTr("1 month"), months: 1 }, { label: qsTr("3 months"), months: 3 },
                                        { label: qsTr("6 months"), months: 6 }, { label: qsTr("1 year"), months: 12 }]
                                delegate: Rectangle {
                                    required property var modelData
                                    radius: height / 2
                                    implicitHeight: 26
                                    implicitWidth: presetText.implicitWidth + 18
                                    color: presetHover.hovered ? view.pal.surfaceHover : "transparent"
                                    border.width: 1
                                    border.color: view.pal.border
                                    HoverHandler { id: presetHover }
                                    Text {
                                        id: presetText
                                        anchors.centerIn: parent
                                        text: modelData.label
                                        font: theme.captionFont
                                        color: view.pal.textSecondary
                                    }
                                    TapHandler { onTapped: view.setExpiry(modelData.months) }
                                }
                            }
                        }
                    }
                }
            }

            // ---- Icon
            Section {
                id: iconSection
                objectName: "modernQuickEditorIconSection"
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
            }

            // ---- Attachments
            Section {
                id: attachmentSection
                objectName: "modernQuickEditorAttachments"
                pal: view.pal
                iconName: "paperclip"
                title: qsTr("Attachments")
                summary: view.editor.attachmentCount > 0 ? qsTr("%n file(s)", "", view.editor.attachmentCount)
                                                         : qsTr("No files")
                Repeater {
                    model: view.editor.attachments
                    delegate: Item {
                        id: attachmentRow
                        required property var modelData
                        property bool renaming: false
                        Layout.fillWidth: true
                        implicitHeight: 44
                        ModernIcon { x: 0; anchors.verticalCenter: parent.verticalCenter; name: "paperclip"; size: 16; color: view.pal.textSecondary }
                        Column {
                            anchors.left: parent.left
                            anchors.leftMargin: 28
                            anchors.right: attachmentActions.left
                            anchors.rightMargin: 8
                            anchors.verticalCenter: parent.verticalCenter
                            Text {
                                visible: !attachmentRow.renaming
                                width: parent.width
                                text: attachmentRow.modelData.name
                                font: theme.bodyFont
                                color: view.pal.cardText
                                elide: Text.ElideMiddle
                            }
                            PlainInput {
                                id: renameInput
                                visible: attachmentRow.renaming
                                width: parent.width
                                pal: view.pal
                                Accessible.name: qsTr("Attachment name")
                                onAccepted: {
                                    if (view.editor.renameAttachment(attachmentRow.modelData.name, text))
                                        attachmentRow.renaming = false
                                }
                                Keys.onEscapePressed: attachmentRow.renaming = false
                            }
                            Text {
                                text: attachmentRow.modelData.size
                                font: theme.captionFont
                                color: view.pal.cardTextSecondary
                            }
                        }
                        Row {
                            id: attachmentActions
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            RowAction { iconName: "external"; text: qsTr("Open %1").arg(attachmentRow.modelData.name); onClicked: view.editor.openAttachment(attachmentRow.modelData.name) }
                            RowAction { iconName: "save"; text: qsTr("Save %1 to disk").arg(attachmentRow.modelData.name); onClicked: view.editor.saveAttachment(attachmentRow.modelData.name) }
                            RowAction {
                                iconName: "pencil"
                                text: qsTr("Rename %1").arg(attachmentRow.modelData.name)
                                onClicked: {
                                    renameInput.text = attachmentRow.modelData.name
                                    attachmentRow.renaming = true
                                    renameInput.forceActiveFocus()
                                    renameInput.selectAll()
                                }
                            }
                            RowAction { iconName: "trash"; text: qsTr("Remove %1").arg(attachmentRow.modelData.name); onClicked: view.editor.removeAttachment(attachmentRow.modelData.name) }
                        }
                    }
                }
                TextButton {
                    objectName: "modernQuickEditorAddAttachment"
                    text: qsTr("Add files…")
                    iconName: "plus"
                    pal: view.pal
                    onClicked: view.editor.addAttachments()
                }
            }

            // ---- Auto-Type
            Section {
                objectName: "modernQuickEditorAutoType"
                pal: view.pal
                iconName: "keyboard"
                title: qsTr("Auto-Type")
                summary: !autoTypeToggle.checked ? qsTr("Off")
                         : assocModel.count > 0 ? qsTr("On · %n window(s)", "", assocModel.count) : qsTr("On")
                RowLayout {
                    Layout.fillWidth: true
                    Text { Layout.fillWidth: true; text: qsTr("Enable Auto-Type for this entry"); font: theme.bodyFont; color: view.pal.cardText }
                    Toggle { id: autoTypeToggle; objectName: "modernQuickEditorAutoTypeEnabled"; text: qsTr("Enable Auto-Type for this entry"); pal: view.pal; checked: true; onToggled: view.markEdited() }
                }
                RowLayout {
                    Layout.fillWidth: true
                    enabled: autoTypeToggle.checked
                    opacity: enabled ? 1 : 0.5
                    Text { Layout.fillWidth: true; text: qsTr("Use a custom sequence"); font: theme.bodyFont; color: view.pal.cardText }
                    Toggle { id: customSequenceToggle; objectName: "modernQuickEditorCustomSequence"; text: qsTr("Use a custom sequence"); pal: view.pal; onToggled: view.markEdited() }
                }
                Rectangle {
                    Layout.fillWidth: true
                    visible: autoTypeToggle.checked
                    implicitHeight: 36
                    radius: theme.radiusMd
                    color: view.pal.background
                    border.width: 1
                    border.color: sequenceInput.activeFocus ? view.pal.accent : view.pal.border
                    PlainInput {
                        id: sequenceInput
                        objectName: "modernQuickEditorSequence"
                        anchors.fill: parent
                        anchors.leftMargin: 10
                        anchors.rightMargin: 10
                        pal: view.pal
                        font: theme.monoFont
                        readOnly: !customSequenceToggle.checked
                        opacity: customSequenceToggle.checked ? 1 : 0.6
                        Accessible.name: qsTr("Auto-Type sequence")
                        onTextEdited: view.markEdited()
                    }
                }
                Text {
                    visible: autoTypeToggle.checked
                    text: qsTr("Window associations")
                    font: theme.captionFont
                    color: view.pal.cardTextSecondary
                    topPadding: 4
                }
                Repeater {
                    id: assocRepeater
                    model: assocModel
                    delegate: RowLayout {
                        id: assocRow
                        required property int index
                        required property string window
                        required property string sequence
                        readonly property string windowText: windowInput.text
                        readonly property string sequenceText: assocSequence.text
                        visible: autoTypeToggle.checked
                        Layout.fillWidth: true
                        spacing: 6
                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: 34
                            radius: theme.radiusMd
                            color: view.pal.background
                            border.width: 1
                            border.color: windowInput.activeFocus ? view.pal.accent : view.pal.border
                            PlainInput {
                                id: windowInput
                                anchors.fill: parent
                                anchors.leftMargin: 8
                                anchors.rightMargin: 8
                                pal: view.pal
                                text: assocRow.window
                                placeholderText: qsTr("Window title (wildcards allowed)")
                                Accessible.name: qsTr("Window title")
                                onTextEdited: view.markEdited()
                            }
                        }
                        Rectangle {
                            Layout.preferredWidth: 170
                            implicitHeight: 34
                            radius: theme.radiusMd
                            color: view.pal.background
                            border.width: 1
                            border.color: assocSequence.activeFocus ? view.pal.accent : view.pal.border
                            PlainInput {
                                id: assocSequence
                                anchors.fill: parent
                                anchors.leftMargin: 8
                                anchors.rightMargin: 8
                                pal: view.pal
                                font: theme.monoFont
                                text: assocRow.sequence
                                placeholderText: qsTr("Default sequence")
                                Accessible.name: qsTr("Sequence for this window")
                                onTextEdited: view.markEdited()
                            }
                        }
                        RowAction { iconName: "trash"; text: qsTr("Remove window"); onClicked: { assocModel.remove(assocRow.index); view.markEdited() } }
                    }
                }
                TextButton {
                    visible: autoTypeToggle.checked
                    text: qsTr("Add window")
                    iconName: "plus"
                    pal: view.pal
                    onClicked: { assocModel.append({ window: "", sequence: "" }); view.markEdited() }
                }
            }

            // ---- Browser integration
            Section {
                objectName: "modernQuickEditorBrowser"
                visible: view.editor.browserAvailable
                pal: view.pal
                iconName: "globe"
                title: qsTr("Browser Integration")
                Text {
                    Layout.fillWidth: true
                    visible: view.editor.browserOverridden
                    wrapMode: Text.WordWrap
                    text: qsTr("Some settings are set by the group and cannot be changed here.")
                    font: theme.captionFont
                    color: view.pal.cardTextSecondary
                }
                Repeater {
                    id: browserRepeater
                    model: view.editor.browserOptions
                    delegate: RowLayout {
                        required property var modelData
                        readonly property string optionKey: modelData.key
                        readonly property bool optionEnabled: modelData.enabled
                        property alias checked: browserToggle.checked
                        Layout.fillWidth: true
                        enabled: modelData.enabled
                        opacity: enabled ? 1 : 0.55
                        Text { Layout.fillWidth: true; text: modelData.label; font: theme.bodyFont; color: view.pal.cardText; wrapMode: Text.WordWrap }
                        Toggle {
                            id: browserToggle
                            text: modelData.label
                            pal: view.pal
                            checked: modelData.checked
                            onToggled: view.markEdited()
                        }
                    }
                }
            }

            // ---- History
            Section {
                objectName: "modernQuickEditorHistory"
                visible: !view.editor.creating
                pal: view.pal
                iconName: "history"
                title: qsTr("History")
                summary: view.editor.history.length > 0 ? qsTr("%n previous version(s)", "", view.editor.history.length)
                                                        : qsTr("No previous versions")
                Repeater {
                    model: view.editor.history
                    delegate: Item {
                        id: historyRow
                        required property var modelData
                        Layout.fillWidth: true
                        implicitHeight: 46
                        Column {
                            anchors.left: parent.left
                            anchors.right: historyActions.left
                            anchors.rightMargin: 8
                            anchors.verticalCenter: parent.verticalCenter
                            Text { width: parent.width; text: historyRow.modelData.time; font: theme.bodyFont; color: view.pal.cardText; elide: Text.ElideRight }
                            Text {
                                width: parent.width
                                text: [historyRow.modelData.title, historyRow.modelData.username].filter(t => t.length > 0).join("  ·  ")
                                font: theme.captionFont
                                color: view.pal.cardTextSecondary
                                elide: Text.ElideRight
                            }
                        }
                        Row {
                            id: historyActions
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 2
                            TextButton { text: qsTr("Restore"); pal: view.pal; onClicked: view.editor.restoreHistory(historyRow.modelData.index) }
                            RowAction { iconName: "trash"; text: qsTr("Delete this version"); onClicked: view.editor.deleteHistory(historyRow.modelData.index) }
                        }
                    }
                }
                TextButton {
                    visible: view.editor.history.length > 1
                    text: qsTr("Delete all history")
                    iconName: "trash"
                    pal: view.pal
                    onClicked: view.editor.deleteAllHistory()
                }
            }

            // ---- One-time password (TotpSetupDialog rules; the secret is filled on demand and read in C++)
            Section {
                id: totpSection
                objectName: "modernQuickEditorTotp"
                pal: view.pal
                iconName: "clock"
                title: qsTr("One-time password")
                summary: view.totpRemoved ? qsTr("Removed when you save")
                         : view.totpEditing ? (view.editor.hasTotp ? qsTr("Editing") : qsTr("New"))
                         : view.editor.hasTotp ? qsTr("Configured") : qsTr("Not set up")
                Text {
                    Layout.fillWidth: true
                    visible: view.editor.totpWarning.length > 0 && !view.totpRemoved
                    wrapMode: Text.WordWrap
                    text: view.editor.totpWarning
                    font: theme.captionFont
                    color: view.pal.warning
                }
                RowLayout {
                    Layout.fillWidth: true
                    visible: !view.totpEditing
                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: view.totpRemoved ? qsTr("The one-time password will be removed when you save.")
                              : view.editor.hasTotp ? qsTr("Codes are generated from a secret stored in this entry.")
                              : qsTr("Add the secret shown by the website (often as a QR code with a text alternative).")
                        font: theme.bodyFont
                        color: view.pal.cardTextSecondary
                    }
                    TextButton {
                        objectName: "modernQuickEditorTotpEdit"
                        text: view.editor.hasTotp && !view.totpRemoved ? qsTr("Edit") : qsTr("Set up")
                        iconName: view.editor.hasTotp && !view.totpRemoved ? "pencil" : "plus"
                        pal: view.pal
                        onClicked: view.startTotpEdit()
                    }
                    TextButton {
                        objectName: "modernQuickEditorTotpRemove"
                        visible: view.editor.hasTotp && !view.totpRemoved
                        text: qsTr("Remove")
                        iconName: "trash"
                        pal: view.pal
                        onClicked: {
                            if (view.editor.confirmRemoveTotp()) {
                                totpSecret.text = ""
                                view.totpRemoved = true
                                view.totpChanged = true
                            }
                        }
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    visible: view.totpEditing
                    spacing: 8
                    Text { text: qsTr("Secret key (Base32)"); font: theme.captionFont; color: view.pal.cardTextSecondary }
                    RowLayout {
                        Layout.fillWidth: true
                        BoxInput {
                            Layout.fillWidth: true
                            PlainInput {
                                id: totpSecret
                                objectName: "modernQuickEditorTotpSecret"
                                anchors.fill: parent
                                anchors.leftMargin: 10
                                anchors.rightMargin: 10
                                pal: view.pal
                                secret: true
                                revealed: view.totpRevealed
                                placeholderText: "JBSWY3DPEHPK3PXP"
                                Accessible.name: qsTr("One-time password secret key")
                                onTextEdited: { view.totpChanged = true; view.totpRemoved = false; view.markEdited() }
                            }
                        }
                        IconButton {
                            iconName: view.totpRevealed ? "eye-off" : "eye"
                            text: view.totpRevealed ? qsTr("Hide secret") : qsTr("Show secret")
                            pal: view.pal
                            onClicked: view.totpRevealed = !view.totpRevealed
                        }
                    }
                    Segmented {
                        id: totpType
                        objectName: "modernQuickEditorTotpType"
                        pal: view.pal
                        options: [{ value: "default", label: qsTr("Default (6 digits, 30 s)") },
                                  { value: "steam", label: qsTr("Steam") },
                                  { value: "custom", label: qsTr("Custom") }]
                        onActivated: (v) => { value = v; view.totpChanged = true; view.markEdited() }
                    }
                    GridLayout {
                        visible: totpType.value === "custom"
                        columns: 2
                        columnSpacing: 12
                        rowSpacing: 8
                        Text { text: qsTr("Algorithm"); font: theme.bodyFont; color: view.pal.cardText }
                        Segmented {
                            id: totpAlgorithm
                            objectName: "modernQuickEditorTotpAlgorithm"
                            pal: view.pal
                            options: view.editor.totpAlgorithms
                            onActivated: (v) => { value = v; view.totpChanged = true; view.markEdited() }
                        }
                        Text { text: qsTr("Time step (seconds)"); font: theme.bodyFont; color: view.pal.cardText }
                        NumberBox { id: totpStep; objectName: "modernQuickEditorTotpStep"; from: 1; to: 86400; label: qsTr("Time step"); onEdited: view.totpChanged = true }
                        Text { text: qsTr("Code size (digits)"); font: theme.bodyFont; color: view.pal.cardText }
                        NumberBox { id: totpDigits; objectName: "modernQuickEditorTotpDigits"; from: 6; to: 10; label: qsTr("Code size"); onEdited: view.totpChanged = true }
                    }
                }
            }

            // ---- Passkey (metadata only; the private key never leaves the entry)
            Section {
                objectName: "modernQuickEditorPasskey"
                visible: view.editor.passkeysAvailable && !view.editor.creating
                pal: view.pal
                iconName: "key"
                title: qsTr("Passkey")
                summary: view.editor.hasPasskey ? view.editor.passkeyRelyingParty : qsTr("None")
                InfoRow { visible: view.editor.hasPasskey; label: qsTr("Website"); value: view.editor.passkeyRelyingParty }
                InfoRow { visible: view.editor.hasPasskey; label: qsTr("Username"); value: view.editor.passkeyUsername }
                Text {
                    Layout.fillWidth: true
                    visible: !view.editor.hasPasskey
                    wrapMode: Text.WordWrap
                    text: qsTr("This entry has no passkey. You can import one exported from another password manager.")
                    font: theme.bodyFont
                    color: view.pal.cardTextSecondary
                }
                Row {
                    spacing: 6
                    TextButton {
                        objectName: "modernQuickEditorPasskeyImport"
                        text: qsTr("Import passkey…")
                        iconName: "plus"
                        pal: view.pal
                        onClicked: view.editor.importPasskey(view.form())
                    }
                    TextButton {
                        objectName: "modernQuickEditorPasskeyRemove"
                        visible: view.editor.hasPasskey
                        text: qsTr("Remove passkey")
                        iconName: "trash"
                        pal: view.pal
                        onClicked: view.editor.removePasskey()
                    }
                }
            }

            // ---- SSH agent (KeeAgentSettings; the private key is only read in C++)
            Section {
                id: sshSection
                objectName: "modernQuickEditorSsh"
                visible: view.editor.sshAvailable
                pal: view.pal
                iconName: "layers"
                title: qsTr("SSH Agent")
                summary: sshType.value === "attachment" ? (sshAttachment.currentText.length > 0 ? sshAttachment.currentText : qsTr("No key"))
                         : (sshFile.text.length > 0 ? sshFile.text.split("/").pop() : qsTr("No key"))
                onExpandedChanged: if (expanded) view.refreshSshKey(false)

                Segmented {
                    id: sshType
                    objectName: "modernQuickEditorSshType"
                    pal: view.pal
                    options: [{ value: "attachment", label: qsTr("Attachment") }, { value: "file", label: qsTr("External file") }]
                    onActivated: (v) => { value = v; view.sshEdited() }
                }
                RowLayout {
                    Layout.fillWidth: true
                    visible: sshType.value === "attachment"
                    Dropdown {
                        id: sshAttachment
                        objectName: "modernQuickEditorSshAttachment"
                        Layout.fillWidth: true
                        model: [""].concat(view.editor.attachments.map(a => a.name).filter(n => n !== "KeeAgent.settings"))
                        Accessible.name: qsTr("Private key attachment")
                        onActivated: view.sshEdited()
                    }
                    TextButton {
                        objectName: "modernQuickEditorSshGenerate"
                        text: qsTr("Generate…")
                        iconName: "dice"
                        pal: view.pal
                        onClicked: sshGenerator.visible = !sshGenerator.visible
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    visible: sshType.value === "file"
                    BoxInput {
                        Layout.fillWidth: true
                        PlainInput {
                            id: sshFile
                            objectName: "modernQuickEditorSshFile"
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            pal: view.pal
                            placeholderText: qsTr("Path to the private key")
                            Accessible.name: qsTr("Private key file")
                            onTextEdited: view.sshEdited()
                        }
                    }
                    TextButton {
                        text: qsTr("Browse…")
                        iconName: "folder-open"
                        pal: view.pal
                        onClicked: {
                            const file = view.editor.browsePrivateKey()
                            if (file.length > 0) {
                                sshFile.text = file
                                view.sshEdited()
                            }
                        }
                    }
                }
                // Inline key generator (OpenSSHKeyGen; the key is stored as a new attachment)
                Rectangle {
                    id: sshGenerator
                    objectName: "modernQuickEditorSshGenerator"
                    property string keyType: "Ed25519"
                    property string bits: "256"
                    visible: false
                    Layout.fillWidth: true
                    radius: theme.radiusMd
                    color: view.pal.background
                    border.width: 1
                    border.color: view.pal.border
                    implicitHeight: generatorColumn.implicitHeight + 24
                    ColumnLayout {
                        id: generatorColumn
                        x: 12
                        y: 12
                        width: parent.width - 24
                        spacing: 8
                        Text { text: qsTr("New SSH key"); font: theme.bodyStrongFont; color: view.pal.cardText }
                        Segmented {
                            pal: view.pal
                            value: sshGenerator.keyType
                            options: [{ value: "Ed25519", label: "Ed25519" }, { value: "ECDSA", label: "ECDSA" }, { value: "RSA", label: "RSA" }]
                            onActivated: (v) => {
                                sshGenerator.keyType = v
                                sshGenerator.bits = v === "RSA" ? "3072" : "256"
                            }
                        }
                        Segmented {
                            visible: sshGenerator.keyType !== "Ed25519"
                            pal: view.pal
                            value: sshGenerator.bits
                            options: sshGenerator.keyType === "RSA"
                                     ? [{ value: "2048", label: "2048" }, { value: "3072", label: "3072" }, { value: "4096", label: "4096" }]
                                     : [{ value: "256", label: "256" }, { value: "384", label: "384" }, { value: "521", label: "521" }]
                            onActivated: (v) => sshGenerator.bits = v
                        }
                        BoxInput {
                            Layout.fillWidth: true
                            PlainInput {
                                id: sshComment
                                anchors.fill: parent
                                anchors.leftMargin: 10
                                anchors.rightMargin: 10
                                pal: view.pal
                                text: view.editor.sshDefaultComment
                                placeholderText: qsTr("Comment")
                                Accessible.name: qsTr("Key comment")
                            }
                        }
                        Row {
                            spacing: 6
                            TextButton {
                                objectName: "modernQuickEditorSshCreate"
                                text: qsTr("Generate key")
                                primary: true
                                pal: view.pal
                                onClicked: {
                                    const name = view.editor.generateSshKey(sshGenerator.keyType, parseInt(sshGenerator.bits), sshComment.text)
                                    if (name.length > 0) {
                                        sshGenerator.visible = false
                                        sshType.value = "attachment"
                                        Qt.callLater(() => {
                                            sshAttachment.currentIndex = sshAttachment.find(name)
                                            view.sshEdited()
                                        })
                                    }
                                }
                            }
                            TextButton { text: qsTr("Cancel"); pal: view.pal; onClicked: sshGenerator.visible = false }
                        }
                    }
                }
                // Public key information
                InfoRow { label: qsTr("Fingerprint"); value: view.sshInfo.fingerprint || qsTr("n/a"); mono: true }
                InfoRow { label: qsTr("Comment"); value: view.sshInfo.comment || qsTr("n/a") }
                Rectangle {
                    Layout.fillWidth: true
                    visible: (view.sshInfo.publicKey || "").length > 0
                    radius: theme.radiusMd
                    color: view.pal.background
                    border.width: 1
                    border.color: view.pal.border
                    implicitHeight: publicKeyText.implicitHeight + 16
                    TextEdit {
                        id: publicKeyText
                        objectName: "modernQuickEditorSshPublicKey"
                        x: 10
                        y: 8
                        width: parent.width - 52
                        readOnly: true
                        selectByMouse: true
                        wrapMode: TextEdit.WrapAnywhere
                        text: view.sshInfo.publicKey || ""
                        font: theme.monoFont
                        color: view.pal.cardText
                        Accessible.name: qsTr("Public key")
                    }
                    RowAction {
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 4
                        iconName: "copy"
                        text: qsTr("Copy public key")
                        onClicked: view.editor.copyPublicKey(publicKeyText.text)
                    }
                }
                Flow {
                    Layout.fillWidth: true
                    spacing: 6
                    TextButton {
                        visible: view.sshInfo.encrypted === true
                        text: qsTr("Decrypt")
                        iconName: "lock"
                        pal: view.pal
                        onClicked: view.refreshSshKey(true)
                    }
                    TextButton {
                        objectName: "modernQuickEditorSshAdd"
                        visible: view.editor.sshAgentRunning
                        text: qsTr("Add to agent")
                        pal: view.pal
                        onClicked: view.editor.addKeyToAgent(view.sshForm(), usernameRow.input.text, passwordRow.input)
                    }
                    TextButton {
                        visible: view.editor.sshAgentRunning
                        text: qsTr("Remove from agent")
                        pal: view.pal
                        onClicked: view.editor.removeKeyFromAgent(view.sshForm(), usernameRow.input.text, passwordRow.input)
                    }
                    TextButton {
                        visible: view.editor.sshAgentRunning
                        text: qsTr("Clear agent")
                        pal: view.pal
                        onClicked: view.editor.clearAgent()
                    }
                }
                Text {
                    Layout.fillWidth: true
                    visible: !view.editor.sshAgentRunning
                    wrapMode: Text.WordWrap
                    text: qsTr("The SSH agent is not running.")
                    font: theme.captionFont
                    color: view.pal.cardTextSecondary
                }
                SwitchRow { id: sshAddAtOpen; objectName: "modernQuickEditorSshAddAtOpen"; text: qsTr("Add key to agent when database is opened/unlocked"); onToggled: view.sshEdited() }
                SwitchRow { id: sshRemoveAtClose; objectName: "modernQuickEditorSshRemoveAtClose"; text: qsTr("Remove key from agent when database is closed/locked"); onToggled: view.sshEdited() }
                SwitchRow { id: sshConfirm; objectName: "modernQuickEditorSshConfirm"; text: qsTr("Require user confirmation when this key is used"); onToggled: view.sshEdited() }
                SwitchRow { id: sshUseLifetime; objectName: "modernQuickEditorSshUseLifetime"; text: qsTr("Remove key from agent after a while"); onToggled: view.sshEdited() }
                RowLayout {
                    visible: sshUseLifetime.checked
                    Text { text: qsTr("Lifetime (seconds)"); font: theme.bodyFont; color: view.pal.cardText }
                    NumberBox { id: sshLifetime; objectName: "modernQuickEditorSshLifetime"; from: 0; to: 999999999; label: qsTr("Key lifetime"); onEdited: view.sshEdited() }
                }
            }

            // ---- Advanced: reports, colors, properties and plugin data
            Section {
                objectName: "modernQuickEditorAdvanced"
                pal: view.pal
                iconName: "shield"
                title: qsTr("Advanced")
                SwitchRow { id: excludeToggle; objectName: "modernQuickEditorExcludeReports"; text: qsTr("Exclude from database reports") }
                ColorRow { objectName: "modernQuickEditorForeground"; label: qsTr("Text color"); color: view.fgColor; onPicked: (c) => view.fgColor = c }
                ColorRow { objectName: "modernQuickEditorBackground"; label: qsTr("Background color"); color: view.bgColor; onPicked: (c) => view.bgColor = c }
                Text {
                    visible: !view.editor.creating
                    text: qsTr("Properties")
                    font: theme.captionFont
                    color: view.pal.cardTextSecondary
                    topPadding: 6
                }
                InfoRow { visible: !view.editor.creating; label: qsTr("UUID"); value: view.editor.uuid; mono: true }
                InfoRow { visible: !view.editor.creating; label: qsTr("Created"); value: view.editor.created }
                InfoRow { visible: !view.editor.creating; label: qsTr("Modified"); value: view.editor.lastModified }
                InfoRow { visible: !view.editor.creating; label: qsTr("Accessed"); value: view.editor.lastAccessed }
                Text {
                    visible: view.editor.customData.length > 0
                    text: qsTr("Plugin data")
                    font: theme.captionFont
                    color: view.pal.cardTextSecondary
                    topPadding: 6
                }
                Repeater {
                    model: view.editor.customData
                    delegate: RowLayout {
                        objectName: "modernQuickEditorPluginData"
                        required property var modelData
                        Layout.fillWidth: true
                        Column {
                            Layout.fillWidth: true
                            Text { width: parent.width; text: modelData.key; font: theme.bodyFont; color: view.pal.cardText; elide: Text.ElideMiddle }
                            Text { width: parent.width; text: modelData.value; font: theme.captionFont; color: view.pal.cardTextSecondary; elide: Text.ElideRight }
                        }
                        RowAction { iconName: "trash"; text: qsTr("Delete %1").arg(modelData.key); onClicked: view.editor.removeCustomData(modelData.key) }
                    }
                }
            }
        }
    }
}
