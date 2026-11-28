// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickBridge for the contract.

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Password generator popup. Generation and settings are upstream's (QuickPasswordGenerator); the generated
// password only lives in the preview input: C++ writes it there and copies it into the target input.
Popup {
    id: popup
    objectName: "modernQuickGenerator"
    required property var generator
    property var pal: theme.details
    // The input that receives the password ("Use password"); none for the standalone generator
    property Item target: null
    property var result: ({})
    property bool revealed: true
    signal used()

    // Settings (PasswordGenerator_* config keys)
    property int type: 0
    property int length: 20
    property bool lower: true
    property bool upper: true
    property bool numbers: true
    property bool special: false
    property bool eascii: false
    property bool advanced: false
    property bool braces: false
    property bool punctuation: false
    property bool quotes: false
    property bool dashes: false
    property bool math: false
    property string additional: ""
    property string excluded: ""
    property bool excludeAlike: true
    property bool ensureEvery: true
    property int wordCount: 7
    property string separator: " "
    property string wordList: ""
    property int wordCase: 0

    function settings() {
        return { type: type, length: length, lower: lower, upper: upper, numbers: numbers, special: special,
                 eascii: eascii, advanced: advanced, braces: braces, punctuation: punctuation, quotes: quotes,
                 dashes: dashes, math: math, additional: additional, excluded: excluded,
                 excludeAlike: excludeAlike, ensureEvery: ensureEvery, wordCount: wordCount,
                 separator: separator, wordList: wordList, wordCase: wordCase }
    }
    function load() {
        const s = generator.settings()
        for (const key in s)
            popup[key] = s[key]
        if (wordList.length === 0 && generator.wordLists.length > 0)
            wordList = generator.wordLists[0].value
    }
    function regenerate() { result = generator.generate(settings(), output) }
    function change(key, value) { popup[key] = value; Qt.callLater(regenerate) }
    function use() {
        if (target && generator.use(settings(), output, target)) {
            used()
            close()
        }
    }

    modal: true
    focus: true
    padding: 18
    width: Math.min(460, parent ? parent.width - 32 : 460)
    onAboutToShow: { load(); regenerate(); output.forceActiveFocus() }
    onClosed: { generator.saveSettings(settings()); output.text = "" }

    background: Rectangle {
        radius: theme.radiusLg + 2
        color: popup.pal.surface
        border.width: 1
        border.color: popup.pal.border
    }
    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, popup.pal.dark ? 0.45 : 0.18) }

    component Chip: AbstractButton {
        id: chip
        property bool on: false
        signal changed(bool on)
        checkable: false
        implicitHeight: 30
        implicitWidth: chipText.implicitWidth + 24
        hoverEnabled: true
        Accessible.role: Accessible.CheckBox
        Accessible.checked: on
        Accessible.name: text
        onClicked: changed(!on)
        background: Rectangle {
            radius: height / 2
            color: chip.on ? Qt.rgba(popup.pal.accent.r, popup.pal.accent.g, popup.pal.accent.b, popup.pal.dark ? 0.28 : 0.14)
                           : chip.hovered ? popup.pal.surfaceHover : "transparent"
            border.width: 1
            border.color: chip.on ? popup.pal.accent : popup.pal.border
        }
        contentItem: Text {
            textFormat: Text.PlainText
            id: chipText
            text: chip.text
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            font: theme.monoFont
            color: chip.on ? popup.pal.accent : popup.pal.cardTextSecondary
        }
    }

    component Range: Slider {
        id: range
        Layout.fillWidth: true
        stepSize: 1
        snapMode: Slider.SnapAlways
        background: Rectangle {
            x: range.leftPadding
            y: range.topPadding + range.availableHeight / 2 - height / 2
            width: range.availableWidth
            height: 4
            radius: 2
            color: popup.pal.border
            Rectangle { width: range.visualPosition * parent.width; height: parent.height; radius: 2; color: popup.pal.accent }
        }
        handle: Rectangle {
            x: range.leftPadding + range.visualPosition * (range.availableWidth - width)
            y: range.topPadding + range.availableHeight / 2 - height / 2
            width: 18
            height: 18
            radius: 9
            color: popup.pal.surface
            border.width: 2
            border.color: popup.pal.accent
        }
    }

    component Field: Rectangle {
        default property alias input: fieldInput.data
        implicitHeight: 34
        radius: theme.radiusMd
        color: popup.pal.background
        border.width: 1
        border.color: popup.pal.border
        Item { id: fieldInput; anchors.fill: parent; anchors.leftMargin: 10; anchors.rightMargin: 10 }
    }

    contentItem: ColumnLayout {
        spacing: 12
        Keys.onEscapePressed: popup.close()

        RowLayout {
            Layout.fillWidth: true
            Text { textFormat: Text.PlainText; Layout.fillWidth: true; text: qsTr("Generate password"); font: theme.titleFont; color: popup.pal.cardText }
            Segmented {
                objectName: "modernQuickGeneratorType"
                pal: popup.pal
                value: String(popup.type)
                options: [{ value: "0", label: qsTr("Password") }, { value: "1", label: qsTr("Passphrase") }]
                onActivated: (v) => popup.change("type", Number(v))
            }
        }

        // Preview: the only place the generated password lives
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: Math.max(52, output.implicitHeight + 24)
            radius: theme.radiusMd
            color: popup.pal.background
            border.width: 1
            border.color: popup.pal.border
            PlainInput {
                id: output
                objectName: "modernQuickGeneratorOutput"
                anchors.left: parent.left
                anchors.right: outputActions.left
                anchors.leftMargin: 12
                anchors.rightMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                pal: popup.pal
                secret: true
                revealed: popup.revealed
                font: theme.monoFont
                wrapMode: TextInput.WrapAnywhere
                Accessible.name: qsTr("Generated password")
                Keys.onReturnPressed: popup.use()
                Keys.onEnterPressed: popup.use()
            }
            Row {
                id: outputActions
                anchors.right: parent.right
                anchors.rightMargin: 6
                anchors.verticalCenter: parent.verticalCenter
                IconButton { iconName: popup.revealed ? "eye-off" : "eye"; text: popup.revealed ? qsTr("Hide password") : qsTr("Show password"); pal: popup.pal; onClicked: popup.revealed = !popup.revealed }
                IconButton { objectName: "modernQuickGeneratorRegenerate"; iconName: "reset"; text: qsTr("Regenerate password"); pal: popup.pal; onClicked: popup.regenerate() }
                IconButton { iconName: "copy"; text: qsTr("Copy password"); pal: popup.pal; onClicked: popup.generator.copy(output) }
            }
        }

        // Strength (computed in C++)
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Row {
                spacing: 3
                Repeater {
                    model: 4
                    delegate: Rectangle {
                        required property int index
                        width: 30
                        height: 4
                        radius: 2
                        color: popup.result.quality >= 0 && index < Math.max(1, popup.result.quality) ? strength.color : popup.pal.border
                    }
                }
            }
            Text {
                textFormat: Text.PlainText
                id: strength
                objectName: "modernQuickGeneratorStrength"
                Layout.fillWidth: true
                font: theme.captionFont
                text: popup.result.valid === false ? qsTr("Select at least one character group")
                      : qsTr("%1 · %2 bits · %3 characters")
                        .arg([qsTr("Bad"), qsTr("Poor"), qsTr("Weak"), qsTr("Good"), qsTr("Excellent")][Math.max(0, popup.result.quality || 0)])
                        .arg(Math.round(popup.result.entropy || 0)).arg(popup.result.length || 0)
                color: popup.result.valid === false || popup.result.quality <= 1 ? popup.pal.error
                       : popup.result.quality === 2 ? popup.pal.warning : popup.pal.success
            }
        }

        // ---- Password options
        ColumnLayout {
            Layout.fillWidth: true
            visible: popup.type === 0
            spacing: 10
            RowLayout {
                Layout.fillWidth: true
                Text { textFormat: Text.PlainText; text: qsTr("Length"); font: theme.bodyFont; color: popup.pal.cardText }
                Range {
                    objectName: "modernQuickGeneratorLength"
                    from: 1
                    to: 128
                    value: popup.length
                    Accessible.name: qsTr("Password length")
                    onMoved: popup.change("length", value)
                }
                NumberBox { implicitWidth: 64; pal: popup.pal; from: 1; to: 999; value: popup.length; label: qsTr("Password length"); onEdited: popup.change("length", value) }
            }
            Flow {
                Layout.fillWidth: true
                spacing: 6
                Chip { text: "a-z"; on: popup.lower; Accessible.name: qsTr("Lower case"); onChanged: (v) => popup.change("lower", v) }
                Chip { text: "A-Z"; on: popup.upper; Accessible.name: qsTr("Upper case"); onChanged: (v) => popup.change("upper", v) }
                Chip { text: "0-9"; on: popup.numbers; Accessible.name: qsTr("Numbers"); onChanged: (v) => popup.change("numbers", v) }
                Chip { text: popup.advanced ? "# $ % & @ ^ ` ~" : "/ * + & …"; on: popup.special; Accessible.name: qsTr("Special characters"); onChanged: (v) => popup.change("special", v) }
                Chip { visible: popup.advanced; text: "{ [ ( ) ] }"; on: popup.braces; Accessible.name: qsTr("Braces"); onChanged: (v) => popup.change("braces", v) }
                Chip { visible: popup.advanced; text: ". , : ;"; on: popup.punctuation; Accessible.name: qsTr("Punctuation"); onChanged: (v) => popup.change("punctuation", v) }
                Chip { visible: popup.advanced; text: "\" '"; on: popup.quotes; Accessible.name: qsTr("Quotes"); onChanged: (v) => popup.change("quotes", v) }
                Chip { visible: popup.advanced; text: "\\ / | _ -"; on: popup.dashes; Accessible.name: qsTr("Dashes and slashes"); onChanged: (v) => popup.change("dashes", v) }
                Chip { visible: popup.advanced; text: "< * + ! ? ="; on: popup.math; Accessible.name: qsTr("Math symbols"); onChanged: (v) => popup.change("math", v) }
                Chip { text: "Ö ¿ ©"; on: popup.eascii; Accessible.name: qsTr("Extended ASCII"); onChanged: (v) => popup.change("eascii", v) }
            }
            RowLayout {
                Layout.fillWidth: true
                Text { textFormat: Text.PlainText; Layout.fillWidth: true; text: qsTr("Advanced options"); font: theme.bodyFont; color: popup.pal.cardText }
                Toggle { objectName: "modernQuickGeneratorAdvanced"; text: qsTr("Advanced options"); pal: popup.pal; checked: popup.advanced; onToggled: popup.change("advanced", checked) }
            }
            GridLayout {
                Layout.fillWidth: true
                visible: popup.advanced
                columns: 2
                columnSpacing: 10
                rowSpacing: 8
                Text { textFormat: Text.PlainText; text: qsTr("Also choose from"); font: theme.bodyFont; color: popup.pal.cardText }
                Field {
                    Layout.fillWidth: true
                    PlainInput { anchors.fill: parent; pal: popup.pal; font: theme.monoFont; text: popup.additional; Accessible.name: qsTr("Additional characters"); onTextEdited: popup.change("additional", text) }
                }
                Text { textFormat: Text.PlainText; text: qsTr("Do not include"); font: theme.bodyFont; color: popup.pal.cardText }
                Field {
                    Layout.fillWidth: true
                    PlainInput { anchors.fill: parent; pal: popup.pal; font: theme.monoFont; text: popup.excluded; Accessible.name: qsTr("Excluded characters"); onTextEdited: popup.change("excluded", text) }
                }
                Text { textFormat: Text.PlainText; Layout.columnSpan: 1; text: qsTr("Exclude look-alike characters"); font: theme.bodyFont; color: popup.pal.cardText }
                Toggle { Layout.alignment: Qt.AlignRight; text: qsTr("Exclude look-alike characters"); pal: popup.pal; checked: popup.excludeAlike; onToggled: popup.change("excludeAlike", checked) }
                Text { textFormat: Text.PlainText; text: qsTr("Pick characters from every group"); font: theme.bodyFont; color: popup.pal.cardText }
                Toggle { Layout.alignment: Qt.AlignRight; text: qsTr("Pick characters from every group"); pal: popup.pal; checked: popup.ensureEvery; onToggled: popup.change("ensureEvery", checked) }
            }
        }

        // ---- Passphrase options
        ColumnLayout {
            Layout.fillWidth: true
            visible: popup.type === 1
            spacing: 10
            RowLayout {
                Layout.fillWidth: true
                Text { textFormat: Text.PlainText; text: qsTr("Words"); font: theme.bodyFont; color: popup.pal.cardText }
                Range {
                    objectName: "modernQuickGeneratorWords"
                    from: 1
                    to: 40
                    value: popup.wordCount
                    Accessible.name: qsTr("Word count")
                    onMoved: popup.change("wordCount", value)
                }
                NumberBox { implicitWidth: 64; pal: popup.pal; from: 1; to: 100; value: popup.wordCount; label: qsTr("Word count"); onEdited: popup.change("wordCount", value) }
            }
            RowLayout {
                Layout.fillWidth: true
                Text { textFormat: Text.PlainText; text: qsTr("Separator"); font: theme.bodyFont; color: popup.pal.cardText }
                Field {
                    Layout.preferredWidth: 70
                    PlainInput { anchors.fill: parent; pal: popup.pal; font: theme.monoFont; text: popup.separator; Accessible.name: qsTr("Word separator"); onTextEdited: popup.change("separator", text) }
                }
                Item { Layout.fillWidth: true }
                Segmented {
                    pal: popup.pal
                    value: String(popup.wordCase)
                    options: [{ value: "0", label: "abc" }, { value: "1", label: "ABC" }, { value: "2", label: "Abc" }, { value: "3", label: "aBc" }]
                    onActivated: (v) => popup.change("wordCase", Number(v))
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Text { textFormat: Text.PlainText; text: qsTr("Word list"); font: theme.bodyFont; color: popup.pal.cardText }
                Dropdown {
                    id: wordListBox
                    Layout.fillWidth: true
                    pal: popup.pal
                    model: popup.generator ? popup.generator.wordLists.map(w => w.label) : []
                    currentIndex: popup.generator ? Math.max(0, popup.generator.wordLists.findIndex(w => w.value === popup.wordList)) : 0
                    Accessible.name: qsTr("Word list")
                    onActivated: (i) => popup.change("wordList", popup.generator.wordLists[i].value)
                }
            }
            Text {
                textFormat: Text.PlainText
                visible: popup.result.wordListValid === false
                text: qsTr("The selected word list has too few words.")
                font: theme.captionFont
                color: popup.pal.warning
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 4
            Item { Layout.fillWidth: true }
            TextButton { text: popup.target ? qsTr("Cancel") : qsTr("Close"); pal: popup.pal; onClicked: popup.close() }
            TextButton {
                objectName: "modernQuickGeneratorUse"
                visible: popup.target !== null
                enabled: popup.result.valid === true
                text: qsTr("Use password")
                iconName: "check"
                primary: true
                pal: popup.pal
                onClicked: popup.use()
            }
        }
    }
}
