// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickNewDatabase for the contract.

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import org.keepassxc.modern as Modern

// "New database": three steps over the standard wizard, which creates the database. The password only lives
// in the two SecretInput items (and, once confirmed, in the standard fields); it is never a property here.
Rectangle {
    id: page
    objectName: "modernQuickNewDatabaseRoot"
    readonly property var pal: theme.main
    readonly property int step: wizard.step
    readonly property var start: wizard.initial
    function lum(c) { return 0.299 * c.r + 0.587 * c.g + 0.114 * c.b }
    readonly property bool surfaceIsLighter: lum(pal.surface) >= lum(pal.content)
    readonly property color fieldColor: surfaceIsLighter ? pal.surface : pal.content
    color: surfaceIsLighter ? pal.content : pal.surface

    // Values of the steps (the password is not one of them)
    property int decryptionTime: start.decryptionTime
    // The standard encryption page, mirrored (see QuickNewDatabase)
    readonly property var enc: wizard.encryption
    readonly property bool advanced: enc.advanced === true
    property int quality: -1
    property bool mismatch: false
    property bool shown: false

    readonly property var titles: [qsTr("Name your database"), qsTr("Encryption"), qsTr("Protect it with a password")]
    readonly property var subtitles: [
        qsTr("A name to tell it apart from your other databases, and a description if you want one."),
        qsTr("How the database is encrypted. You can change this later in the database settings."),
        qsTr("The password is the only way into the database. It cannot be recovered if you forget it.")]

    function form() {
        return { name: nameInput.text, description: descriptionInput.text,
                 decryptionTime: page.decryptionTime }
    }
    function goOn() {
        if (page.step === 2)
            page.mismatch = !wizard.passwordsMatch()
        wizard.next(form())
    }
    function focusStep() {
        if (page.step === 0) { nameInput.forceActiveFocus(); nameInput.selectAll() }
        else if (page.step === 1) timeSlider.forceActiveFocus()
        else passwordInput.forceActiveFocus()
    }
    onStepChanged: Qt.callLater(focusStep)
    Component.onCompleted: {
        wizard.setPasswordInputs(passwordInput, repeatInput)
        Qt.callLater(focusStep)
    }
    Keys.onEscapePressed: wizard.cancel()

    component Field: Rectangle {
        id: field
        property string label
        property alias text: fieldInput.text
        property alias input: fieldInput
        property alias placeholder: fieldInput.placeholderText
        signal accepted()
        Layout.fillWidth: true
        implicitHeight: 56
        radius: theme.radiusLg
        color: page.fieldColor
        border.width: fieldInput.activeFocus ? 2 : 1
        border.color: fieldInput.activeFocus ? page.pal.accent : page.pal.border
        Text {
            textFormat: Text.PlainText
            x: 14
            y: 8
            text: field.label
            font: theme.captionFont
            color: page.pal.textSecondary
        }
        PlainInput {
            id: fieldInput
            x: 14
            y: 26
            width: parent.width - 28
            pal: page.pal
            Accessible.name: field.label
            onAccepted: field.accepted()
            Keys.onEscapePressed: wizard.cancel()
        }
        TapHandler { onTapped: fieldInput.forceActiveFocus() }
    }

    component SecretField: Rectangle {
        id: secretField
        property string label
        property alias input: secretInput
        property bool failed: false
        signal edited()
        signal accepted()
        Layout.fillWidth: true
        implicitHeight: 56
        radius: theme.radiusLg
        color: page.fieldColor
        border.width: secretInput.activeFocus || failed ? 2 : 1
        border.color: failed ? page.pal.error : secretInput.activeFocus ? page.pal.accent : page.pal.border
        Text {
            textFormat: Text.PlainText
            x: 14
            y: 8
            text: secretField.label
            font: theme.captionFont
            color: page.pal.textSecondary
        }
        // Not a TextField: the typed password cannot be read from QML (see SecretInput)
        Modern.SecretInput {
            id: secretInput
            x: 14
            y: 27
            width: parent.width - 28 - secretField.trailing
            revealed: page.shown
            font: theme.bodyFont
            revealedFont: theme.monoFont
            color: page.pal.cardText
            placeholderColor: page.pal.textTertiary
            selectionColor: Qt.rgba(page.pal.accent.r, page.pal.accent.g, page.pal.accent.b, 0.35)
            Accessible.role: Accessible.EditableText
            Accessible.name: secretField.label
            Accessible.passwordEdit: true
            Accessible.focusable: true
            onEdited: secretField.edited()
            onAccepted: secretField.accepted()
            Keys.onEscapePressed: wizard.cancel()
            // Keystrokes are shielded from other processes while it has focus (macOS Secure Event Input)
            onActiveFocusChanged: inputGuard.protect(secretInput, activeFocus)
        }
        property int trailing: 0
        TapHandler { onTapped: secretInput.forceActiveFocus() }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 32
        anchors.topMargin: 28
        anchors.bottomMargin: 24
        spacing: 0

        // Where we are
        Row {
            objectName: "modernQuickNewDatabaseSteps"
            spacing: 6
            Repeater {
                model: 3
                delegate: Rectangle {
                    required property int index
                    width: index === page.step ? 28 : 8
                    height: 8
                    radius: 4
                    color: index <= page.step ? page.pal.accent : page.pal.border
                    Behavior on width { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
                }
            }
        }
        Text {
            textFormat: Text.PlainText
            Layout.topMargin: 6
            text: qsTr("Step %1 of 3").arg(page.step + 1)
            font: theme.captionFont
            color: page.pal.textTertiary
        }
        Text {
            textFormat: Text.PlainText
            objectName: "modernQuickNewDatabaseTitle"
            Layout.fillWidth: true
            Layout.topMargin: 14
            text: page.titles[page.step] || ""
            font: theme.headlineFont
            color: page.pal.textPrimary
            wrapMode: Text.WordWrap
            Accessible.role: Accessible.Heading
        }
        Text {
            textFormat: Text.PlainText
            Layout.fillWidth: true
            Layout.topMargin: 6
            text: page.subtitles[page.step] || ""
            font: theme.bodyFont
            color: page.pal.textSecondary
            wrapMode: Text.WordWrap
        }

        // ---- Step 1: name and description
        ColumnLayout {
            visible: page.step === 0
            Layout.fillWidth: true
            Layout.topMargin: 24
            spacing: 12
            Field {
                id: nameField
                label: qsTr("Database name")
                input.objectName: "modernQuickNewDatabaseName"
                text: page.start.name
                onAccepted: descriptionInput.forceActiveFocus()
            }
            Field {
                id: descriptionField
                label: qsTr("Description")
                placeholder: qsTr("Optional")
                input.objectName: "modernQuickNewDatabaseDescription"
                onAccepted: page.goOn()
            }
        }

        // ---- Step 2: encryption
        ColumnLayout {
            visible: page.step === 1
            Layout.fillWidth: true
            Layout.topMargin: 24
            spacing: 14
            Segmented {
                objectName: "modernQuickNewDatabaseMode"
                pal: page.pal
                value: page.advanced ? "advanced" : "basic"
                options: [{ value: "basic", label: qsTr("Basic") }, { value: "advanced", label: qsTr("Advanced") }]
                onActivated: (v) => wizard.setAdvanced(v === "advanced")
            }
            Rectangle {
                visible: !page.advanced
                Layout.fillWidth: true
                implicitHeight: timeColumn.implicitHeight + 32
                radius: theme.radiusLg
                color: page.fieldColor
                border.width: 1
                border.color: page.pal.border
                ColumnLayout {
                    id: timeColumn
                    x: 16
                    y: 16
                    width: parent.width - 32
                    spacing: 6
                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            textFormat: Text.PlainText
                            Layout.fillWidth: true
                            text: qsTr("Decryption time")
                            font: theme.bodyStrongFont
                            color: page.pal.cardText
                        }
                        Text {
                            textFormat: Text.PlainText
                            objectName: "modernQuickNewDatabaseTime"
                            text: wizard.timeText(page.decryptionTime)
                            font: theme.bodyStrongFont
                            color: page.pal.accent
                        }
                    }
                    Slider {
                        id: timeSlider
                        objectName: "modernQuickNewDatabaseSlider"
                        Layout.fillWidth: true
                        from: page.start.minDecryptionTime
                        to: page.start.maxDecryptionTime
                        stepSize: 100
                        snapMode: Slider.SnapAlways
                        value: page.decryptionTime
                        onMoved: page.decryptionTime = Math.round(value / 100) * 100
                        Accessible.name: qsTr("Decryption time")
                        implicitHeight: 28
                        background: Rectangle {
                            x: timeSlider.leftPadding
                            y: timeSlider.topPadding + timeSlider.availableHeight / 2 - height / 2
                            width: timeSlider.availableWidth
                            height: 4
                            radius: 2
                            color: page.pal.border
                            Rectangle {
                                width: timeSlider.visualPosition * parent.width
                                height: parent.height
                                radius: 2
                                color: page.pal.accent
                            }
                        }
                        handle: Rectangle {
                            x: timeSlider.leftPadding + timeSlider.visualPosition * (timeSlider.availableWidth - width)
                            y: timeSlider.topPadding + timeSlider.availableHeight / 2 - height / 2
                            width: 18
                            height: 18
                            radius: 9
                            color: page.pal.accent
                            border.width: timeSlider.visualFocus ? 3 : 2
                            border.color: timeSlider.visualFocus ? page.pal.focusRing : page.fieldColor
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Text { textFormat: Text.PlainText; text: wizard.timeText(page.start.minDecryptionTime); font: theme.captionFont; color: page.pal.textTertiary }
                        Item { Layout.fillWidth: true }
                        Text { textFormat: Text.PlainText; text: wizard.timeText(page.start.maxDecryptionTime); font: theme.captionFont; color: page.pal.textTertiary }
                    }
                    Text {
                        textFormat: Text.PlainText
                        Layout.fillWidth: true
                        Layout.topMargin: 4
                        text: qsTr("Higher values offer more protection, but opening the database will take longer.")
                        font: theme.captionFont
                        color: page.pal.textSecondary
                        wrapMode: Text.WordWrap
                    }
                }
            }
            // The parameters themselves, held and checked by the standard page
            Rectangle {
                visible: page.advanced
                Layout.fillWidth: true
                implicitHeight: advancedGrid.implicitHeight + 28
                radius: theme.radiusLg
                color: page.fieldColor
                border.width: 1
                border.color: page.pal.border
                GridLayout {
                    id: advancedGrid
                    x: 16
                    y: 14
                    width: parent.width - 32
                    columns: 2
                    rowSpacing: 10
                    columnSpacing: 12
                    component Label: Text {
                        textFormat: Text.PlainText
                        font: theme.bodyFont
                        color: page.pal.cardText
                        Layout.preferredWidth: 170
                    }
                    Label { text: qsTr("Encryption algorithm") }
                    Dropdown {
                        objectName: "modernQuickNewDatabaseCipher"
                        Layout.fillWidth: true
                        pal: page.pal
                        model: page.enc.ciphers || []
                        currentIndex: page.enc.cipher === undefined ? -1 : page.enc.cipher
                        Accessible.name: qsTr("Encryption algorithm")
                        onActivated: (index) => wizard.setCipher(index)
                    }
                    Label { text: qsTr("Key derivation function") }
                    Dropdown {
                        objectName: "modernQuickNewDatabaseKdf"
                        Layout.fillWidth: true
                        pal: page.pal
                        model: page.enc.kdfs || []
                        currentIndex: page.enc.kdf === undefined ? -1 : page.enc.kdf
                        Accessible.name: qsTr("Key derivation function")
                        onActivated: (index) => wizard.setKdf(index)
                    }
                    Label { text: qsTr("Transform rounds") }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        NumberBox {
                            objectName: "modernQuickNewDatabaseRounds"
                            Layout.fillWidth: true
                            label: qsTr("Transform rounds")
                            pal: page.pal
                            from: page.enc.roundsMin || 1
                            to: page.enc.roundsMax || 1000000000
                            value: page.enc.rounds || 0
                            onEdited: wizard.setRounds(value)
                        }
                        TextButton {
                            objectName: "modernQuickNewDatabaseBenchmark"
                            text: page.enc.benchmarkText || qsTr("Benchmark")
                            pal: page.pal
                            onClicked: wizard.benchmark()
                        }
                    }
                    Label { visible: page.enc.argon2 === true; text: qsTr("Memory usage (MiB)") }
                    NumberBox {
                        objectName: "modernQuickNewDatabaseMemory"
                        visible: page.enc.argon2 === true
                        Layout.fillWidth: true
                        label: qsTr("Memory usage (MiB)")
                        pal: page.pal
                        from: page.enc.memoryMin || 1
                        to: page.enc.memoryMax || 1048576
                        value: page.enc.memory || 0
                        onEdited: wizard.setMemory(value)
                    }
                    Label { visible: page.enc.argon2 === true; text: qsTr("Parallelism (threads)") }
                    NumberBox {
                        objectName: "modernQuickNewDatabaseParallelism"
                        visible: page.enc.argon2 === true
                        Layout.fillWidth: true
                        label: qsTr("Parallelism (threads)")
                        pal: page.pal
                        from: page.enc.parallelismMin || 1
                        to: page.enc.parallelismMax || 128
                        value: page.enc.parallelism || 0
                        onEdited: wizard.setParallelism(value)
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 12
                Text {
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    text: qsTr("Database format")
                    font: theme.bodyFont
                    color: page.pal.textPrimary
                }
                Segmented {
                    objectName: "modernQuickNewDatabaseFormat"
                    pal: page.pal
                    enabled: page.enc.formatLocked !== true
                    value: page.enc.kdbx3 === true ? "kdbx3" : "kdbx4"
                    options: [{ value: "kdbx4", label: qsTr("KDBX 4 (recommended)") }, { value: "kdbx3", label: qsTr("KDBX 3") }]
                    onActivated: (v) => wizard.setFormat(v === "kdbx3")
                }
            }
        }

        // ---- Step 3: password
        ColumnLayout {
            visible: page.step === 2
            Layout.fillWidth: true
            Layout.topMargin: 24
            spacing: 12
            SecretField {
                id: passwordField
                label: qsTr("Password")
                input.objectName: "modernQuickNewDatabasePassword"
                trailing: 34
                onEdited: {
                    page.quality = wizard.passwordQuality()
                    page.mismatch = false
                }
                onAccepted: repeatInput.forceActiveFocus()
                IconButton {
                    objectName: "modernQuickNewDatabaseReveal"
                    anchors.right: parent.right
                    anchors.rightMargin: 10
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: page.shown ? "eye-off" : "eye"
                    text: page.shown ? qsTr("Hide password") : qsTr("Show password")
                    pal: page.pal
                    onClicked: page.shown = !page.shown
                }
                // A password left shown is masked again after a while
                Timer { interval: 60000; running: page.shown; onTriggered: page.shown = false }
            }
            // Strength, as the standard field rates it
            RowLayout {
                id: strength
                Layout.fillWidth: true
                Layout.leftMargin: 2
                Layout.rightMargin: 2
                spacing: 4
                opacity: page.quality >= 0 ? 1 : 0.4
                readonly property color tone: page.quality <= 1 ? page.pal.error
                                            : page.quality === 2 ? page.pal.warning : page.pal.success
                Repeater {
                    model: 4
                    delegate: Rectangle {
                        required property int index
                        Layout.fillWidth: true
                        implicitHeight: 4
                        radius: 2
                        // Bad and poor fill one bar, weak two, good three, excellent four
                        color: page.quality >= 0 && index < Math.max(1, page.quality) ? strength.tone : page.pal.border
                    }
                }
                Text {
                    textFormat: Text.PlainText
                    objectName: "modernQuickNewDatabaseQuality"
                    Layout.leftMargin: 8
                    Layout.preferredWidth: 70
                    horizontalAlignment: Text.AlignRight
                    text: page.quality < 0 ? "" : [qsTr("Bad"), qsTr("Poor"), qsTr("Weak"), qsTr("Good"), qsTr("Excellent")][page.quality]
                    font: theme.captionFont
                    color: page.quality >= 0 ? strength.tone : page.pal.textTertiary
                }
            }
            SecretField {
                id: repeatField
                label: qsTr("Confirm password")
                input.objectName: "modernQuickNewDatabaseRepeat"
                failed: page.mismatch
                onEdited: page.mismatch = false
                onAccepted: page.goOn()
            }
            Text {
                textFormat: Text.PlainText
                objectName: "modernQuickNewDatabaseMessage"
                Layout.fillWidth: true
                visible: text.length > 0
                text: wizard.message
                font: theme.captionFont
                color: page.pal.error
                wrapMode: Text.WordWrap
                Accessible.role: Accessible.AlertMessage
            }
        }

        Item { Layout.fillHeight: true }

        // What the page does not cover is the standard wizard's
        AbstractButton {
            id: standardLink
            objectName: "modernQuickNewDatabaseStandard"
            visible: page.step === 2
            Layout.bottomMargin: 14
            hoverEnabled: true
            focusPolicy: Qt.TabFocus
            text: qsTr("Add a key file or a hardware key…")
            Accessible.name: text
            onClicked: wizard.useStandard(page.form())
            background: Item {}
            contentItem: Text {
                textFormat: Text.PlainText
                text: standardLink.text
                font: theme.bodyFont
                color: page.pal.accent
                Rectangle {
                    visible: standardLink.hovered || standardLink.visualFocus
                    anchors.bottom: parent.bottom
                    width: parent.width
                    height: 1
                    color: page.pal.accent
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            TextButton {
                objectName: "modernQuickNewDatabaseCancel"
                text: qsTr("Cancel")
                pal: page.pal
                onClicked: wizard.cancel()
            }
            Item { Layout.fillWidth: true }
            TextButton {
                objectName: "modernQuickNewDatabaseBack"
                visible: page.step > 0
                text: qsTr("Back")
                pal: page.pal
                onClicked: wizard.back()
            }
            TextButton {
                objectName: "modernQuickNewDatabaseNext"
                text: page.step === 2 ? qsTr("Create database") : qsTr("Continue")
                primary: true
                pal: page.pal
                onClicked: page.goOn()
            }
        }
    }

    // The inputs by the names the functions above use
    readonly property Item nameInput: nameField.input
    readonly property Item descriptionInput: descriptionField.input
    readonly property Item passwordInput: passwordField.input
    readonly property Item repeatInput: repeatField.input
}
