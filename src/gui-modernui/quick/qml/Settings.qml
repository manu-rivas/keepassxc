// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickSettings for the contract.

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Application settings: every page of the standard settings, built from QuickSettings.pages / sections /
// shortcuts. Nothing is stored until Save.
Rectangle {
    id: view
    objectName: "modernQuickSettings"
    required property var settings
    readonly property var pal: theme.details
    property string currentPage: "general"
    // Edited values by id (items and their numbers); starts from the stored values
    property var values: ({})
    // Items by id, for enabledBy / disabledBy chains
    property var itemsById: ({})
    // Pending shortcut changes {action index: portable text}
    property var shortcutChanges: ({})
    property string fingerprint
    property string messageText
    color: pal.background

    function load() {
        const next = {}
        const byId = {}
        for (const section of view.settings.sections) {
            for (const item of section.items) {
                if (item.id) {
                    next[item.id] = item.value
                    byId[item.id] = item
                }
                if (item.number)
                    next[item.number.id] = item.number.value
                if (item.type === "certificate")
                    view.fingerprint = item.value
            }
        }
        view.values = next
        view.itemsById = byId
        view.shortcutChanges = {}
    }
    function setValue(id, value) {
        const next = Object.assign({}, view.values)
        next[id] = value
        const item = view.itemsById[id]
        // Dependent options, as the standard page's toggled() slots
        const follow = item ? (value === true ? item.whenOn : value === false ? item.whenOff : null) : null
        if (follow) {
            for (const other in follow) {
                const target = view.itemsById[other]
                if (target && !target.managed)
                    next[other] = follow[other]
            }
        }
        view.values = next
    }
    function isActive(item) {
        if (!item || !item.enabled)
            return false
        if (item.disabledBy && view.values[item.disabledBy] === true)
            return false
        if (item.enabledBy)
            return view.values[item.enabledBy] === true && isActive(view.itemsById[item.enabledBy])
        return true
    }
    function save() {
        const all = Object.assign({}, view.values)
        all.shortcuts = view.shortcutChanges
        return view.settings.save(all)
    }
    function shortcutText(index, stored) {
        const key = String(index)
        return view.settings.nativeShortcut(key in view.shortcutChanges ? view.shortcutChanges[key] : stored)
    }
    function setShortcut(index, portable) {
        const key = String(index)
        const next = Object.assign({}, view.shortcutChanges)
        if (portable.length > 0) {
            const conflict = view.settings.shortcutConflict(index, portable, next)
            if (conflict.name !== undefined) {
                if (!view.settings.confirmShortcutConflict(conflict.name, portable))
                    return
                next[String(conflict.index)] = ""
            }
        }
        next[key] = portable
        view.shortcutChanges = next
    }

    Component.onCompleted: { load(); forceActiveFocus() }
    Connections {
        target: view.settings
        function onSectionsChanged() { view.load() }
        function onMessage(text) { view.messageText = text }
    }

    Keys.onPressed: (event) => {
        if (event.key === Qt.Key_Escape) {
            kpxc.closePage()
            event.accepted = true
        } else if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter)
                   && (event.modifiers & Qt.ControlModifier)) {
            view.save()
            event.accepted = true
        }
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
                objectName: "modernQuickSettingsCancel"
                text: qsTr("Cancel")
                pal: view.pal
                onClicked: kpxc.closePage()
            }
            Text {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                text: qsTr("Settings")
                font: theme.bodyStrongFont
                color: view.pal.textSecondary
                elide: Text.ElideRight
            }
            TextButton {
                objectName: "modernQuickSettingsSave"
                text: qsTr("Save")
                iconName: "check"
                primary: true
                pal: view.pal
                onClicked: view.save()
            }
        }
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: view.pal.border }
    }

    // ---- Pages
    Flow {
        id: tabs
        anchors.top: topBar.bottom
        anchors.topMargin: 12
        x: content.x
        width: content.width
        spacing: 6
        z: 1
        Repeater {
            model: view.settings.pages
            delegate: AbstractButton {
                id: tab
                required property var modelData
                readonly property bool active: view.currentPage === modelData.id
                objectName: "modernQuickSettingsPage_" + modelData.id
                implicitHeight: 32
                implicitWidth: tabRow.implicitWidth + 24
                hoverEnabled: true
                focusPolicy: Qt.TabFocus
                text: modelData.title
                Accessible.name: text
                Accessible.role: Accessible.PageTab
                Accessible.checked: active
                onClicked: { view.currentPage = modelData.id; flick.contentY = 0 }
                background: Rectangle {
                    radius: 16
                    color: tab.active ? Qt.rgba(view.pal.accent.r, view.pal.accent.g, view.pal.accent.b,
                                                view.pal.dark ? 0.26 : 0.13)
                                      : tab.hovered ? view.pal.surfaceHover : "transparent"
                    border.width: tab.visualFocus ? 2 : 1
                    border.color: tab.visualFocus ? view.pal.focusRing : tab.active ? view.pal.accent : view.pal.border
                }
                contentItem: Item {
                    implicitWidth: tabRow.implicitWidth
                    implicitHeight: tabRow.implicitHeight
                    Row {
                        id: tabRow
                        anchors.centerIn: parent
                        spacing: 7
                        ModernIcon {
                            anchors.verticalCenter: parent.verticalCenter
                            name: tab.modelData.icon
                            size: 14
                            color: tab.active ? view.pal.accent : view.pal.cardTextSecondary
                        }
                        Text {
                            textFormat: Text.PlainText
                            anchors.verticalCenter: parent.verticalCenter
                            text: tab.text
                            font: tab.active ? theme.bodyStrongFont : theme.bodyFont
                            color: tab.active ? view.pal.accent : view.pal.cardText
                        }
                    }
                }
            }
        }
    }

    Flickable {
        id: flick
        objectName: "modernQuickSettingsFlick"
        anchors.top: tabs.bottom
        anchors.topMargin: 6
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        contentHeight: content.implicitHeight + 40
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

        ColumnLayout {
            id: content
            x: Math.max(20, (flick.width - width) / 2)
            y: 10
            width: Math.min(flick.width - 40, 720)
            spacing: 14

            // Messages from saving, importing or registering the Auto-Type shortcut
            Notice {
                visible: view.messageText.length > 0
                text: view.messageText
                level: "error"
            }

            Repeater {
                model: view.settings.sections
                delegate: Rectangle {
                    id: card
                    required property var modelData
                    visible: modelData.page === view.currentPage
                    Layout.fillWidth: true
                    radius: theme.radiusLg + 2
                    color: view.pal.surface
                    border.width: 1
                    border.color: view.pal.border
                    implicitHeight: visible ? cardColumn.implicitHeight + 28 : 0
                    ColumnLayout {
                        id: cardColumn
                        x: 16
                        y: 14
                        width: parent.width - 32
                        spacing: 12
                        RowLayout {
                            spacing: 10
                            ModernIcon { name: card.modelData.icon; size: 16; color: view.pal.accent }
                            Text {
                                textFormat: Text.PlainText
                                Layout.fillWidth: true
                                text: card.modelData.title
                                font: theme.bodyStrongFont
                                color: view.pal.cardText
                                wrapMode: Text.WordWrap
                            }
                        }
                        Repeater {
                            model: card.visible ? card.modelData.items : []
                            delegate: SettingRow {}
                        }
                    }
                }
            }

            ShortcutsPane {
                visible: view.currentPage === "shortcuts"
                Layout.fillWidth: true
            }
        }
    }

    // ---- One setting
    component SettingRow: ColumnLayout {
        id: row
        required property var modelData
        readonly property bool active: view.isActive(modelData)
        readonly property string type: modelData.type
        Layout.fillWidth: true
        // Options that depend on another one are indented under it
        Layout.leftMargin: modelData.enabledBy && type === "bool" ? 18 : 0
        spacing: 6
        opacity: active || type === "info" ? 1 : 0.5

        RowLayout {
            visible: row.type !== "info" && row.type !== "proxyMessage" && row.type !== "button"
            Layout.fillWidth: true
            spacing: 12
            Text {
                textFormat: Text.PlainText
                visible: text.length > 0
                Layout.fillWidth: row.type !== "text"
                Layout.preferredWidth: row.type === "text" ? 170 : -1
                text: row.modelData.label || ""
                font: theme.bodyFont
                color: view.pal.cardText
                wrapMode: Text.WordWrap
            }
            Item { visible: !row.modelData.label && row.type !== "text"; Layout.fillWidth: true }
            Text {
                textFormat: Text.PlainText
                visible: row.modelData.managed === true
                text: qsTr("Managed")
                font: theme.captionFont
                color: view.pal.cardTextSecondary
            }

            // bool, with an optional number
            NumberBox {
                objectName: row.modelData.number ? "modernQuickSettings_" + row.modelData.number.id : ""
                visible: !!row.modelData.number
                enabled: row.active && view.values[row.modelData.id] === true
                         && !(row.modelData.number && row.modelData.number.managed)
                opacity: enabled ? 1 : 0.5
                implicitWidth: 80
                pal: view.pal
                label: row.modelData.label || ""
                from: row.modelData.number ? row.modelData.number.from : 0
                to: row.modelData.number ? row.modelData.number.to : 0
                value: row.modelData.number ? view.values[row.modelData.number.id] ?? 0 : 0
                onEdited: view.setValue(row.modelData.number.id, value)
            }
            Text {
                textFormat: Text.PlainText
                visible: !!row.modelData.number
                text: row.modelData.number ? row.modelData.number.suffix : ""
                font: theme.captionFont
                color: view.pal.cardTextSecondary
            }
            Toggle {
                objectName: row.type === "bool" ? "modernQuickSettings_" + row.modelData.id : ""
                visible: row.type === "bool"
                enabled: row.active
                pal: view.pal
                text: row.modelData.label || ""
                checked: view.values[row.modelData.id] === true
                onClicked: view.setValue(row.modelData.id, checked)
            }

            // number
            NumberBox {
                objectName: row.type === "number" ? "modernQuickSettings_" + row.modelData.id : ""
                visible: row.type === "number"
                enabled: row.active
                implicitWidth: 90
                pal: view.pal
                label: row.modelData.label || ""
                from: row.modelData.from ?? 0
                to: row.modelData.to ?? 0
                value: row.type === "number" ? view.values[row.modelData.id] ?? 0 : 0
                onEdited: view.setValue(row.modelData.id, value)
            }
            Text {
                textFormat: Text.PlainText
                visible: row.type === "number" && (row.modelData.suffix || "").length > 0
                text: row.modelData.suffix || ""
                font: theme.captionFont
                color: view.pal.cardTextSecondary
            }

            // choice
            Text {
                textFormat: Text.PlainText
                visible: row.type === "choice" && !!row.modelData.note
                text: row.modelData.note || ""
                font: theme.captionFont
                color: view.pal.cardTextSecondary
            }
            Dropdown {
                objectName: row.type === "choice" ? "modernQuickSettings_" + row.modelData.id : ""
                visible: row.type === "choice"
                enabled: row.active
                implicitWidth: 240
                pal: view.pal
                textRole: "label"
                valueRole: "value"
                model: row.type === "choice" ? row.modelData.options : []
                currentIndex: row.type === "choice" ? Math.max(0, indexOfValue(view.values[row.modelData.id])) : -1
                onActivated: view.setValue(row.modelData.id, currentValue)
            }

            // text, with an optional file or folder picker
            InputBox {
                visible: row.type === "text"
                Layout.fillWidth: true
                PlainInput {
                    objectName: row.type === "text" ? "modernQuickSettings_" + row.modelData.id : ""
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 10
                    verticalAlignment: TextInput.AlignVCenter
                    pal: view.pal
                    enabled: row.active
                    placeholderText: row.modelData.placeholder || ""
                    text: row.type === "text" ? view.values[row.modelData.id] ?? "" : ""
                    Accessible.name: row.modelData.label || ""
                    onTextEdited: view.setValue(row.modelData.id, text)
                }
            }
            TextButton {
                visible: row.type === "text" && !!row.modelData.browse
                enabled: row.active
                text: row.modelData.browseLabel || ""
                pal: view.pal
                onClicked: {
                    const picked = view.settings.browse(row.modelData.browse, view.values[row.modelData.id] ?? "")
                    if (picked.length > 0)
                        view.setValue(row.modelData.id, picked)
                }
            }

            // Global Auto-Type shortcut
            TextButton {
                objectName: row.type === "shortcut" ? "modernQuickSettings_" + row.modelData.id : ""
                visible: row.type === "shortcut"
                enabled: row.active
                iconName: "keyboard"
                text: {
                    const value = view.values[row.modelData.id]
                    return value && value.text ? value.text : qsTr("None")
                }
                pal: view.pal
                onClicked: capture.openFor(row.modelData.label, "", (result) => view.setValue(row.modelData.id, result))
            }

            // Read-only value
            Text {
                textFormat: Text.PlainText
                visible: row.type === "readonly"
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignRight
                text: row.type === "readonly" ? row.modelData.value : ""
                font: theme.monoFont
                color: view.pal.cardTextSecondary
                elide: Text.ElideMiddle
            }

            // KeeShare own certificate
            Text {
                textFormat: Text.PlainText
                visible: row.type === "certificate"
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignRight
                text: view.fingerprint.length > 0 ? view.fingerprint : "–"
                font: theme.monoFont
                color: view.pal.cardTextSecondary
                elide: Text.ElideMiddle
            }
            TextButton {
                objectName: row.type === "certificate" ? "modernQuickSettingsGenerateCertificate" : ""
                visible: row.type === "certificate"
                text: row.modelData.buttonLabel || ""
                pal: view.pal
                onClicked: {
                    const result = view.settings.generateCertificate()
                    view.fingerprint = result.fingerprint
                    view.setValue("keeShareSigner", result.signer)
                }
            }
        }

        Notice {
            visible: row.type === "info"
            text: row.modelData.label || ""
            level: row.modelData.level || "info"
            rich: row.modelData.rich === true
        }
        Notice {
            readonly property string proxyText: row.type === "proxyMessage"
                ? view.settings.proxyMessage(view.values.browserEnabled === true,
                                             view.values.browserUseCustomProxy === true,
                                             view.values.browserCustomProxyLocation || "")
                : ""
            objectName: row.type === "proxyMessage" ? "modernQuickSettingsProxyMessage" : ""
            visible: proxyText.length > 0
            text: proxyText
            level: "error"
            rich: true
        }
        TextButton {
            objectName: row.type === "button" ? "modernQuickSettings_" + row.modelData.action : ""
            visible: row.type === "button"
            text: row.modelData.label || ""
            iconName: row.modelData.icon || ""
            pal: view.pal
            onClicked: {
                if (row.modelData.action === "reset")
                    view.settings.resetSettings()
                else if (row.modelData.action === "import")
                    view.settings.importSettings()
                else if (row.modelData.action === "export")
                    view.settings.exportSettings()
            }
        }
    }

    component InputBox: Rectangle {
        implicitHeight: 32
        radius: theme.radiusMd
        color: view.pal.background
        border.width: 1
        border.color: view.pal.border
    }

    component Notice: Rectangle {
        id: notice
        property alias text: noticeText.text
        property string level: "info"
        property bool rich: false
        readonly property color tone: level === "error" ? view.pal.error
                                    : level === "warning" ? view.pal.warning
                                    : level === "positive" ? view.pal.success : view.pal.accent
        Layout.fillWidth: true
        radius: theme.radiusMd
        color: Qt.rgba(tone.r, tone.g, tone.b, view.pal.dark ? 0.16 : 0.09)
        border.width: 1
        border.color: Qt.rgba(tone.r, tone.g, tone.b, 0.4)
        implicitHeight: noticeText.implicitHeight + 18
        Text {
            id: noticeText
            x: 12
            width: parent.width - 24
            anchors.verticalCenter: parent.verticalCenter
            textFormat: notice.rich ? Text.StyledText : Text.PlainText
            font: theme.captionFont
            color: view.pal.cardText
            linkColor: view.pal.accent
            wrapMode: Text.WordWrap
            // Links come from translated texts: only web links are opened
            onLinkActivated: (link) => { if (link.startsWith("https://")) Qt.openUrlExternally(link) }
            HoverHandler { cursorShape: noticeText.hoveredLink ? Qt.PointingHandCursor : Qt.ArrowCursor }
        }
    }

    // ---- Shortcuts (ShortcutSettingsPage)
    component ShortcutsPane: Rectangle {
        id: pane
        property string filter
        radius: theme.radiusLg + 2
        color: view.pal.surface
        border.width: 1
        border.color: view.pal.border
        implicitHeight: visible ? paneColumn.implicitHeight + 28 : 0
        ColumnLayout {
            id: paneColumn
            x: 16
            y: 14
            width: parent.width - 32
            spacing: 6
            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                InputBox {
                    Layout.fillWidth: true
                    ModernIcon {
                        anchors.left: parent.left
                        anchors.leftMargin: 10
                        anchors.verticalCenter: parent.verticalCenter
                        name: "search"
                        size: 14
                        color: view.pal.textTertiary
                    }
                    PlainInput {
                        objectName: "modernQuickSettingsShortcutFilter"
                        anchors.fill: parent
                        anchors.leftMargin: 32
                        anchors.rightMargin: 10
                        verticalAlignment: TextInput.AlignVCenter
                        pal: view.pal
                        placeholderText: qsTr("Filter…")
                        onTextEdited: pane.filter = text.toLowerCase()
                    }
                }
                TextButton {
                    objectName: "modernQuickSettingsResetShortcuts"
                    text: qsTr("Reset Shortcuts")
                    iconName: "reset"
                    pal: view.pal
                    // As the standard page, every action gets its default shortcut (stored on save)
                    onClicked: {
                        const next = {}
                        for (const action of view.settings.shortcuts)
                            next[String(action.index)] = view.settings.defaultShortcut(action.index)
                        view.shortcutChanges = next
                    }
                }
            }
            Text {
                textFormat: Text.PlainText
                Layout.bottomMargin: 4
                text: qsTr("Click an action to change its shortcut")
                font: theme.captionFont
                color: view.pal.cardTextSecondary
            }
            Repeater {
                model: pane.visible ? view.settings.shortcuts : []
                delegate: AbstractButton {
                    id: shortcutRow
                    required property var modelData
                    readonly property string current: view.shortcutText(modelData.index, modelData.shortcut)
                    readonly property bool changed: String(modelData.index) in view.shortcutChanges
                    objectName: "modernQuickSettingsShortcut_" + modelData.index
                    visible: pane.filter.length === 0 || modelData.name.toLowerCase().indexOf(pane.filter) >= 0
                             || current.toLowerCase().indexOf(pane.filter) >= 0
                    Layout.fillWidth: true
                    Layout.preferredHeight: visible ? 34 : 0
                    hoverEnabled: true
                    Accessible.name: modelData.name + (current.length > 0 ? ", " + current : "")
                    onClicked: capture.openFor(modelData.name, view.settings.defaultShortcut(modelData.index),
                                               (result) => view.setShortcut(modelData.index, result.portable || ""))
                    background: Rectangle {
                        radius: theme.radiusMd
                        color: shortcutRow.hovered ? view.pal.surfaceHover : "transparent"
                    }
                    contentItem: RowLayout {
                        spacing: 12
                        Text {
                            textFormat: Text.PlainText
                            Layout.fillWidth: true
                            Layout.leftMargin: 8
                            text: shortcutRow.modelData.name
                            font: theme.bodyFont
                            color: view.pal.cardText
                            elide: Text.ElideRight
                        }
                        Rectangle {
                            visible: shortcutRow.current.length > 0
                            Layout.rightMargin: 8
                            implicitWidth: keyText.implicitWidth + 14
                            implicitHeight: 22
                            radius: theme.radiusSm
                            color: view.pal.background
                            border.width: 1
                            border.color: shortcutRow.changed ? view.pal.accent : view.pal.border
                            Text {
                                textFormat: Text.PlainText
                                id: keyText
                                anchors.centerIn: parent
                                text: shortcutRow.current
                                font: theme.captionFont
                                color: shortcutRow.changed ? view.pal.accent : view.pal.cardTextSecondary
                            }
                        }
                    }
                }
            }
        }
    }

    // ---- Shortcut capture (as ShortcutWidget: a key with at least one modifier)
    Popup {
        id: capture
        objectName: "modernQuickSettingsCapture"
        property string title
        property string defaultPortable
        property var pending: ({})
        property var callback: null
        function openFor(title, defaultPortable, callback) {
            capture.title = title
            capture.defaultPortable = defaultPortable
            capture.pending = ({})
            capture.callback = callback
            capture.open()
        }
        function finish(result) {
            const callback = capture.callback
            capture.close()
            if (callback)
                callback(result)
        }
        // Keys from the test or the window: same handling as a key press in the capture box
        function press(key, modifiers) {
            if (key === Qt.Key_Escape && modifiers === Qt.NoModifier) {
                capture.close()
                return
            }
            const result = view.settings.keySequence(key, modifiers)
            if (result.portable !== undefined)
                capture.pending = result
        }
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: 400
        modal: true
        focus: true
        padding: 20
        closePolicy: Popup.CloseOnPressOutside
        onOpened: keyCatcher.forceActiveFocus()
        Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, view.pal.dark ? 0.45 : 0.18) }
        background: Rectangle {
            radius: theme.radiusLg + 4
            color: view.pal.surface
            border.width: 1
            border.color: view.pal.border
        }
        contentItem: ColumnLayout {
            spacing: 14
            Text {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                text: capture.title
                font: theme.bodyStrongFont
                color: view.pal.cardText
                wrapMode: Text.WordWrap
            }
            Rectangle {
                id: keyCatcher
                Layout.fillWidth: true
                implicitHeight: 54
                radius: theme.radiusMd
                color: view.pal.background
                border.width: activeFocus ? 2 : 1
                border.color: activeFocus ? view.pal.focusRing : view.pal.border
                focus: true
                activeFocusOnTab: true
                Accessible.role: Accessible.EditableText
                Accessible.name: qsTr("Enter Shortcut")
                Text {
                    textFormat: Text.PlainText
                    anchors.centerIn: parent
                    text: capture.pending.text ? capture.pending.text : qsTr("Press the new shortcut")
                    font: capture.pending.text ? theme.titleFont : theme.bodyFont
                    color: capture.pending.text ? view.pal.cardText : view.pal.cardTextSecondary
                }
                Keys.onPressed: (event) => {
                    event.accepted = true
                    capture.press(event.key, event.modifiers)
                }
                TapHandler { onTapped: keyCatcher.forceActiveFocus() }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                TextButton {
                    visible: capture.defaultPortable.length > 0
                    text: qsTr("Restore Defaults")
                    pal: view.pal
                    onClicked: capture.finish({ portable: capture.defaultPortable })
                }
                TextButton {
                    text: qsTr("Clear")
                    pal: view.pal
                    onClicked: capture.finish({ portable: "" })
                }
                Item { Layout.fillWidth: true }
                TextButton {
                    text: qsTr("Cancel")
                    pal: view.pal
                    onClicked: capture.close()
                }
                TextButton {
                    objectName: "modernQuickSettingsCaptureSave"
                    text: qsTr("Save")
                    primary: true
                    enabled: capture.pending.portable !== undefined
                    pal: view.pal
                    onClicked: capture.finish(capture.pending)
                }
            }
        }
    }
}
