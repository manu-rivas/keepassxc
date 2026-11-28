// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickDatabaseSecurity for the contract.

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Database credentials and encryption settings (the Security page of the standard database settings).
//
// Secrets: the new password and its confirmation only live in their PlainInputs. The page passes the inputs
// themselves to QuickDatabaseSecurity (quality, comparison, generator, save); their text is never copied into
// another property. Leaving the password editor clears both inputs, as the standard widget does on cancel.
ColumnLayout {
    id: page
    required property var security
    property var pal: theme.details
    readonly property var texts: security.texts
    readonly property var initial: security.encryption
    spacing: 14

    // Credentials: state of each component, as the pages of KeyComponentWidget ("keep" | "none" | "edit")
    property var states: ({})
    property var previous: ({})
    property bool additional: false
    property int quality: -1
    property bool mismatch: false
    property string keyFilePath: ""

    // Encryption
    property bool advanced: false
    property bool dirty: false
    property int decryptionTime: 1000
    property bool kdbx3: false
    property string cipher: ""
    property string kdf: ""
    property int rounds: 1
    property int memory: 64
    property int parallelism: 4
    property var kdfOptions: []
    readonly property bool argon2: {
        for (const option of page.kdfOptions)
            if (option.value === page.kdf)
                return option.argon2 === true
        return false
    }

    function component(id) {
        for (const c of security.components)
            if (c.id === id)
                return c
        return {}
    }
    function setState(id, state) {
        const prev = Object.assign({}, page.previous)
        prev[id] = page.states[id]
        page.previous = prev
        const next = Object.assign({}, page.states)
        next[id] = state
        page.states = next
        if (id === "password" && state !== "edit") {
            passwordInput.text = ""
            repeatInput.text = ""
            page.quality = -1
            page.mismatch = false
        }
        if (id === "challengeResponse" && state === "edit")
            security.detectHardwareKeys()
        if (id === "keyFile" && state !== "edit")
            page.keyFilePath = ""
    }
    // Back to the page shown before editing (KeyComponentWidget::cancelEdit())
    function cancelEdit(id) {
        const back = page.previous[id]
        setState(id, back && back !== "edit" ? back : (component(id).added ? "keep" : "none"))
    }
    function updatePassword() {
        page.quality = security.passwordQuality(passwordInput)
        page.mismatch = repeatInput.length > 0 && !security.secretsMatch(passwordInput, repeatInput)
    }

    function loadKdfs(keepKdf) {
        page.kdfOptions = security.kdfs(page.kdbx3)
        let choice = page.kdfOptions.length > 0 ? page.kdfOptions[0].value : ""
        for (const option of page.kdfOptions)
            if (option.value === keepKdf)
                choice = option.value
        selectKdf(choice)
    }
    function selectKdf(value) {
        page.kdf = value
        applyParameters(security.kdfParameters(value))
    }
    function applyParameters(p) {
        if (p.rounds !== undefined) page.rounds = p.rounds
        if (p.memory !== undefined) page.memory = p.memory
        if (p.parallelism !== undefined) page.parallelism = p.parallelism
        if (p.decryptionTime !== undefined) page.decryptionTime = p.decryptionTime
    }
    function runBenchmark() {
        applyParameters(security.benchmark(page.kdf, page.memory, page.parallelism, 1000))
        page.dirty = true
    }

    function form() {
        return {
            password: { state: page.states.password, input: passwordInput, repeat: repeatInput },
            keyFile: { state: page.states.keyFile, path: page.keyFilePath },
            challengeResponse: { state: page.states.challengeResponse, slot: slotBox.currentIndex },
            encryption: {
                advanced: page.advanced, dirty: page.dirty, decryptionTime: page.decryptionTime,
                kdbx3: page.kdbx3, cipher: page.cipher, kdf: page.kdf, rounds: page.rounds,
                memory: page.memory, parallelism: page.parallelism
            }
        }
    }

    // Key components as the database has them now; nothing typed is kept
    function resetCredentials() {
        const s = {}
        for (const c of security.components)
            s[c.id] = c.added ? "keep" : "none"
        page.states = s
        page.previous = Object.assign({}, s)
        page.additional = s.keyFile === "keep" || s.challengeResponse === "keep"
        passwordInput.text = ""
        repeatInput.text = ""
        page.quality = -1
        page.mismatch = false
        page.keyFilePath = ""
    }
    Connections {
        target: security
        function onCredentialsApplied() { page.resetCredentials() }
    }

    Component.onCompleted: {
        resetCredentials()
        const e = page.initial
        page.advanced = e.advanced === true
        page.decryptionTime = e.decryptionTime || 1000
        page.kdbx3 = e.kdbx3 === true
        page.cipher = e.cipher || ""
        page.kdfOptions = security.kdfs(page.kdbx3)
        page.kdf = e.kdf || ""
        page.rounds = e.rounds || 1
        page.memory = e.memory || 64
        page.parallelism = e.parallelism || 4
        page.dirty = false
    }

    PasswordGenerator {
        id: generatorPopup
        parent: Overlay.overlay
        x: parent ? Math.round((parent.width - width) / 2) : 0
        y: parent ? Math.round((parent.height - height) / 2) : 0
        generator: kpxc.generator
        pal: page.pal
        target: passwordInput
        onUsed: { security.copySecret(passwordInput, repeatInput); page.updatePassword() }
    }

    component Card: Rectangle {
        id: card
        property string title
        property string iconName
        Layout.fillWidth: true
        radius: theme.radiusLg + 2
        color: page.pal.surface
        border.width: 1
        border.color: page.pal.border
        implicitHeight: cardColumn.implicitHeight + 28
        default property alias rows: cardColumn.data
        ColumnLayout {
            id: cardColumn
            x: 16
            y: 14
            width: parent.width - 32
            spacing: 12
            RowLayout {
                spacing: 10
                ModernIcon { name: card.iconName; size: 16; color: page.pal.accent }
                Text { textFormat: Text.PlainText; text: card.title; font: theme.bodyStrongFont; color: page.pal.cardText }
            }
        }
    }
    component Caption: Text {
        textFormat: Text.PlainText
        Layout.fillWidth: true
        font: theme.captionFont
        color: page.pal.cardTextSecondary
        wrapMode: Text.WordWrap
    }
    component Label: Text {
        textFormat: Text.PlainText
        font: theme.bodyFont
        color: page.pal.cardText
    }
    component Box: Rectangle {
        default property alias content: boxContent.data
        Layout.fillWidth: true
        implicitHeight: 34
        radius: theme.radiusMd
        color: page.pal.background
        border.width: 1
        border.color: page.pal.border
        Item { id: boxContent; anchors.fill: parent; anchors.leftMargin: 10; anchors.rightMargin: 10 }
    }

    // One credential, as KeyComponentWidget: add / set (change or remove) / edit with cancel
    component KeyComponent: ColumnLayout {
        id: keyComponent
        property string componentId
        readonly property var info: page.component(componentId)
        readonly property string state: page.states[componentId] || "none"
        default property alias editor: editorColumn.data
        Layout.fillWidth: true
        spacing: 8
        Text {
            textFormat: Text.PlainText
            text: keyComponent.info.title || ""
            font: theme.bodyStrongFont
            color: page.pal.cardText
        }
        Text {
            Layout.fillWidth: true
            text: keyComponent.info.description || ""
            textFormat: Text.RichText
            font: theme.captionFont
            color: page.pal.cardTextSecondary
            linkColor: page.pal.accent
            wrapMode: Text.WordWrap
            // Links come from translated texts: only web links are opened
            onLinkActivated: (link) => { if (link.startsWith("https://")) Qt.openUrlExternally(link) }
            HoverHandler { cursorShape: parent.hoveredLink.length > 0 ? Qt.PointingHandCursor : Qt.ArrowCursor }
        }
        TextButton {
            objectName: "modernQuickSecurityAdd_" + keyComponent.componentId
            visible: keyComponent.state === "none"
            text: keyComponent.info.addText || ""
            iconName: "plus"
            pal: page.pal
            onClicked: page.setState(keyComponent.componentId, "edit")
        }
        ColumnLayout {
            visible: keyComponent.state === "keep"
            Layout.fillWidth: true
            spacing: 8
            RowLayout {
                spacing: 8
                ModernIcon { name: "check"; size: 14; color: page.pal.success }
                Text {
                    textFormat: Text.PlainText
                    objectName: "modernQuickSecuritySet_" + keyComponent.componentId
                    text: keyComponent.info.setText || ""
                    font: theme.bodyFont
                    color: page.pal.cardText
                }
            }
            Flow {
                Layout.fillWidth: true
                spacing: 8
                TextButton {
                    objectName: "modernQuickSecurityChange_" + keyComponent.componentId
                    text: keyComponent.info.changeText || ""
                    iconName: "pencil"
                    pal: page.pal
                    onClicked: page.setState(keyComponent.componentId, "edit")
                }
                TextButton {
                    objectName: "modernQuickSecurityRemove_" + keyComponent.componentId
                    text: keyComponent.info.removeText || ""
                    iconName: "trash"
                    pal: page.pal
                    onClicked: page.setState(keyComponent.componentId, "none")
                }
            }
        }
        ColumnLayout {
            id: editorColumn
            visible: keyComponent.state === "edit"
            Layout.fillWidth: true
            spacing: 8
        }
        TextButton {
            objectName: "modernQuickSecurityCancel_" + keyComponent.componentId
            visible: keyComponent.state === "edit"
            text: page.texts.cancel
            pal: page.pal
            onClicked: page.cancelEdit(keyComponent.componentId)
        }
    }

    Card {
        objectName: "modernQuickSecurityCredentials"
        title: page.texts.credentials
        iconName: "key"

        KeyComponent {
            componentId: "password"
            Caption { text: page.texts.enterPassword }
            Box {
                RowLayout {
                    anchors.fill: parent
                    spacing: 4
                    PlainInput {
                        id: passwordInput
                        objectName: "modernQuickSecurityPassword"
                        Layout.fillWidth: true
                        pal: page.pal
                        secret: true
                        revealed: revealButton.revealed
                        Accessible.name: page.texts.passwordField
                        onTextEdited: page.updatePassword()
                    }
                    IconButton {
                        id: revealButton
                        property bool revealed: false
                        // Leaving the form (cancel, saved) hides the next password typed here again
                        onVisibleChanged: if (!visible) revealed = false
                        Timer { interval: 60000; running: revealButton.revealed; onTriggered: revealButton.revealed = false }
                        iconName: revealed ? "eye-off" : "eye"
                        text: revealed ? qsTr("Hide password") : qsTr("Show password")
                        pal: page.pal
                        onClicked: revealed = !revealed
                    }
                    IconButton {
                        objectName: "modernQuickSecurityGenerate"
                        iconName: "dice"
                        text: qsTr("Generate password")
                        pal: page.pal
                        onClicked: generatorPopup.open()
                    }
                }
            }
            // Strength meter (quality only; computed in C++ from the input)
            Row {
                visible: page.quality >= 0
                spacing: 8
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
                            color: index < Math.max(1, page.quality) ? strengthLabel.color : page.pal.border
                        }
                    }
                }
                Text {
                    textFormat: Text.PlainText
                    id: strengthLabel
                    objectName: "modernQuickSecurityStrength"
                    anchors.verticalCenter: parent.verticalCenter
                    font: theme.captionFont
                    text: [qsTr("Bad"), qsTr("Poor"), qsTr("Weak"), qsTr("Good"), qsTr("Excellent")][Math.max(0, page.quality)]
                    color: page.quality <= 1 ? page.pal.error : page.quality === 2 ? page.pal.warning : page.pal.success
                }
            }
            Caption { text: page.texts.confirmPassword }
            Box {
                border.color: page.mismatch ? page.pal.error : page.pal.border
                PlainInput {
                    id: repeatInput
                    objectName: "modernQuickSecurityRepeat"
                    anchors.fill: parent
                    pal: page.pal
                    secret: true
                    revealed: revealButton.revealed
                    Accessible.name: page.texts.repeatField
                    onTextEdited: page.updatePassword()
                }
            }
            Caption {
                objectName: "modernQuickSecurityMismatch"
                visible: page.mismatch
                text: page.texts.mismatch
                color: page.pal.error
            }
        }

        TextButton {
            objectName: "modernQuickSecurityAdditional"
            visible: !page.additional
            text: page.texts.additional
            iconName: "shield"
            pal: page.pal
            onClicked: page.additional = true
        }

        Rectangle { visible: page.additional; Layout.fillWidth: true; height: 1; color: page.pal.border }

        KeyComponent {
            componentId: "keyFile"
            visible: page.additional
            Caption { text: page.texts.keyFileInstructions }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Box {
                    PlainInput {
                        id: keyFileInput
                        objectName: "modernQuickSecurityKeyFile"
                        anchors.fill: parent
                        pal: page.pal
                        text: page.keyFilePath
                        onTextEdited: page.keyFilePath = text
                    }
                }
                TextButton {
                    objectName: "modernQuickSecurityBrowseKeyFile"
                    text: page.texts.browseKeyFile
                    Accessible.name: page.texts.browseKeyFileName
                    pal: page.pal
                    onClicked: {
                        const path = security.browseKeyFile()
                        if (path.length > 0)
                            page.keyFilePath = path
                    }
                }
                TextButton {
                    objectName: "modernQuickSecurityCreateKeyFile"
                    text: page.texts.generateKeyFile
                    Accessible.name: page.texts.generateKeyFileName
                    pal: page.pal
                    onClicked: {
                        const path = security.createKeyFile()
                        if (path.length > 0)
                            page.keyFilePath = path
                    }
                }
            }
            Caption { text: page.texts.keyFileNote; color: page.pal.warning }
        }

        Rectangle { visible: page.additional; Layout.fillWidth: true; height: 1; color: page.pal.border }

        KeyComponent {
            componentId: "challengeResponse"
            visible: page.additional
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Dropdown {
                    id: slotBox
                    objectName: "modernQuickSecuritySlot"
                    Layout.fillWidth: true
                    pal: page.pal
                    enabled: security.hardwareKeyState === "found"
                    opacity: enabled ? 1 : 0.6
                    textRole: "label"
                    model: security.hardwareKeyState === "found" ? security.hardwareKeys
                           : [{ label: security.hardwareKeyState === "detecting" ? page.texts.detecting
                                                                                 : security.hardwareKeyMessage }]
                    Accessible.name: page.texts.slotSelection
                }
                IconButton {
                    objectName: "modernQuickSecurityRefreshKeys"
                    iconName: "reset"
                    text: page.texts.refreshHardwareKeys
                    enabled: security.hardwareKeyState !== "detecting"
                    pal: page.pal
                    onClicked: security.detectHardwareKeys()
                }
            }
        }
    }

    Card {
        objectName: "modernQuickSecurityEncryption"
        title: page.texts.encryption
        iconName: "shield"

        Segmented {
            objectName: "modernQuickSecurityMode"
            pal: page.pal
            options: [{ value: "basic", label: page.texts.basic }, { value: "advanced", label: page.texts.advanced }]
            value: page.advanced ? "advanced" : "basic"
            onActivated: (v) => page.advanced = v === "advanced"
        }

        // Basic: decryption time
        ColumnLayout {
            visible: !page.advanced
            Layout.fillWidth: true
            spacing: 6
            RowLayout {
                Layout.fillWidth: true
                Label { Layout.fillWidth: true; text: page.texts.decryptionTime }
                Text {
                    textFormat: Text.PlainText
                    objectName: "modernQuickSecurityDecryptionTimeText"
                    text: security.timeText(page.decryptionTime)
                    font: theme.bodyStrongFont
                    color: page.pal.cardText
                }
            }
            Slider {
                id: timeSlider
                objectName: "modernQuickSecurityDecryptionTime"
                Layout.fillWidth: true
                from: security.minDecryptionTime / 100
                to: security.maxDecryptionTime / 100
                stepSize: 1
                snapMode: Slider.SnapAlways
                value: page.decryptionTime / 100
                Accessible.name: page.texts.decryptionTimeName
                onMoved: { page.decryptionTime = Math.round(value) * 100; page.dirty = true }
                background: Rectangle {
                    x: timeSlider.leftPadding
                    y: timeSlider.topPadding + timeSlider.availableHeight / 2 - height / 2
                    width: timeSlider.availableWidth
                    height: 4
                    radius: 2
                    color: page.pal.border
                    Rectangle { width: timeSlider.visualPosition * parent.width; height: parent.height; radius: 2; color: page.pal.accent }
                }
                handle: Rectangle {
                    x: timeSlider.leftPadding + timeSlider.visualPosition * (timeSlider.availableWidth - width)
                    y: timeSlider.topPadding + timeSlider.availableHeight / 2 - height / 2
                    width: 18
                    height: 18
                    radius: 9
                    color: page.pal.surface
                    border.width: 2
                    border.color: page.pal.accent
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Caption { Layout.fillWidth: true; text: security.timeText(security.minDecryptionTime) }
                Caption { Layout.fillWidth: false; text: security.timeText(security.maxDecryptionTime) }
            }
            Caption { text: page.texts.decryptionTimeNote }
        }

        // Advanced: format, cipher, key derivation
        GridLayout {
            visible: page.advanced
            Layout.fillWidth: true
            columns: 2
            columnSpacing: 12
            rowSpacing: 10

            Label { text: page.texts.format }
            Dropdown {
                objectName: "modernQuickSecurityFormat"
                Layout.fillWidth: true
                pal: page.pal
                enabled: !page.initial.formatLocked
                opacity: enabled ? 1 : 0.5
                textRole: "label"
                valueRole: "value"
                model: [{ value: false, label: page.texts.kdbx4 }, { value: true, label: page.texts.kdbx3 }]
                currentIndex: page.kdbx3 ? 1 : 0
                // A fixed, translated text (never database content)
                ToolTip.visible: hovered
                ToolTip.text: page.texts.formatTip
                Accessible.name: page.texts.format
                onActivated: (index) => {
                    page.kdbx3 = index === 1
                    page.dirty = true
                    page.loadKdfs(page.kdf)
                }
            }
            Item { visible: page.initial.formatLocked === true; implicitWidth: 1 }
            Caption {
                objectName: "modernQuickSecurityFormatLocked"
                visible: page.initial.formatLocked === true
                text: page.texts.formatLocked
            }

            Label { text: page.texts.cipher }
            Dropdown {
                objectName: "modernQuickSecurityCipher"
                Layout.fillWidth: true
                pal: page.pal
                textRole: "label"
                valueRole: "value"
                model: security.ciphers
                currentIndex: Math.max(0, indexOfValue(page.cipher))
                Accessible.name: page.texts.cipher
                onActivated: { page.cipher = currentValue; page.dirty = true }
            }

            Label { text: page.texts.kdf }
            Dropdown {
                objectName: "modernQuickSecurityKdf"
                Layout.fillWidth: true
                pal: page.pal
                textRole: "label"
                valueRole: "value"
                model: page.kdfOptions
                currentIndex: Math.max(0, indexOfValue(page.kdf))
                Accessible.name: page.texts.kdf
                onActivated: { page.dirty = true; page.selectKdf(currentValue) }
            }

            Label { text: page.texts.rounds }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                NumberBox {
                    objectName: "modernQuickSecurityRounds"
                    implicitWidth: 140
                    label: page.texts.rounds
                    pal: page.pal
                    from: 1
                    to: 1000000000
                    value: page.rounds
                    onEdited: { page.rounds = value; page.dirty = true }
                }
                TextButton {
                    objectName: "modernQuickSecurityBenchmark"
                    text: page.texts.benchmark
                    iconName: "clock"
                    pal: page.pal
                    onClicked: page.runBenchmark()
                }
            }

            Label { visible: page.argon2; text: page.texts.memory }
            RowLayout {
                visible: page.argon2
                spacing: 8
                NumberBox {
                    objectName: "modernQuickSecurityMemory"
                    implicitWidth: 140
                    label: page.texts.memory
                    pal: page.pal
                    from: 1
                    to: 1048576
                    value: page.memory
                    onEdited: { page.memory = value; page.dirty = true }
                }
                Caption { Layout.fillWidth: false; text: security.memorySuffix(page.memory).trim() }
            }

            Label { visible: page.argon2; text: page.texts.parallelism }
            RowLayout {
                visible: page.argon2
                spacing: 8
                NumberBox {
                    objectName: "modernQuickSecurityParallelism"
                    implicitWidth: 140
                    label: page.texts.parallelism
                    pal: page.pal
                    from: 1
                    to: 128
                    value: page.parallelism
                    onEdited: { page.parallelism = value; page.dirty = true }
                }
                Caption { Layout.fillWidth: false; text: security.parallelismSuffix(page.parallelism).trim() }
            }
        }
    }
}
