// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickThemeEditor for the contract.

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Appearance page: mode, theme, accent and layout first; per-area colors, the generator and the contrast report
// under "Customize colors"; theme files at the end. Every change applies at once to the whole window.
Rectangle {
    id: view
    objectName: "modernQuickAppearance"
    required property var appearance
    readonly property var pal: theme.details
    color: pal.background

    readonly property var tints: ["#7a7a80", "#3d7bd9", "#0e9f6e", "#7b5cd6", "#d9467a", "#d97a2b", "#1f9bb0", "#a08a5c"]
    property color tint: tints[1]
    property real intensity: 0.5

    function isDark(c) {
        const color = Qt.tint(c, "transparent")
        return 0.2126 * color.r + 0.7152 * color.g + 0.0722 * color.b < 0.5
    }
    function ink(c, strength) {
        return isDark(c) ? Qt.rgba(1, 1, 1, strength) : Qt.rgba(0, 0, 0, strength)
    }

    Keys.onEscapePressed: view.appearance.close()

    // Theme studio: with room for it, a live mock-up of the application stands beside the settings and its
    // parts lead to the setting that styles them. Narrow windows keep the single column with a small preview.
    readonly property bool wide: width >= 900
    readonly property int settingsWidth: 460
    property string scene: "main"
    // The setting last asked for from the mock-up ("accent", "layout", "area:sidebar"...), outlined for a moment
    property string flash
    function focusControl(target) {
        const area = target.indexOf("area:") === 0
        if (area)
            customColors.expanded = true
        view.flash = target
        flashTimer.restart()
        // After the section has opened and the column has been laid out again
        scrollTimer.target = target
        scrollTimer.restart()
    }
    function scrollToControl(target) {
        let item = null
        if (target.indexOf("area:") === 0) {
            item = areaRows
        } else {
            for (let i = 0; i < content.children.length; ++i) {
                if (content.children[i].key === target)
                    item = content.children[i]
            }
        }
        if (!item)
            return
        const y = item.mapToItem(content, 0, 0).y + content.y - 16
        flick.contentY = Math.max(0, Math.min(y, Math.max(0, flick.contentHeight - flick.height)))
    }
    Timer { id: flashTimer; interval: 2200; onTriggered: view.flash = "" }
    Timer { id: scrollTimer; property string target; interval: 240; onTriggered: view.scrollToControl(target) }

    component Card: Rectangle {
        id: card
        property string title
        property string subtitle
        // Name the mock-up uses to point at this card
        property string key
        readonly property bool flashing: key.length > 0 && view.flash === key
        default property alias rows: cardColumn.data
        Layout.fillWidth: true
        radius: theme.radiusLg + 2
        color: view.pal.surface
        border.width: flashing ? 2 : 1
        border.color: flashing ? view.pal.focusRing : view.pal.border
        implicitHeight: cardColumn.implicitHeight + 32
        ColumnLayout {
            id: cardColumn
            x: 18
            y: 16
            width: parent.width - 36
            spacing: 12
            ColumnLayout {
                spacing: 2
                Text { textFormat: Text.PlainText; text: card.title; font: theme.bodyStrongFont; color: view.pal.cardText }
                Text {
                    textFormat: Text.PlainText
                    visible: card.subtitle.length > 0
                    Layout.fillWidth: true
                    text: card.subtitle
                    font: theme.captionFont
                    color: view.pal.cardTextSecondary
                    wrapMode: Text.WordWrap
                }
            }
        }
    }
    component Swatch: AbstractButton {
        id: swatch
        property color swatchColor
        property bool selected: false
        implicitWidth: 34
        implicitHeight: 34
        hoverEnabled: true
        focusPolicy: Qt.TabFocus
        Accessible.name: text
        Accessible.role: Accessible.RadioButton
        Accessible.checked: selected
        Loader {
            anchors.fill: parent
            active: swatch.hovered && swatch.text.length > 0
            sourceComponent: PlainToolTip {
                text: swatch.text
                delay: 500
                visible: true
            }
        }
        background: Item {
            Rectangle {
                anchors.fill: parent
                radius: width / 2
                color: "transparent"
                border.width: swatch.selected || swatch.visualFocus ? 2 : 0
                border.color: swatch.visualFocus && !swatch.selected ? view.pal.focusRing : view.pal.cardText
            }
            Rectangle {
                anchors.fill: parent
                anchors.margins: 4
                radius: width / 2
                color: swatch.swatchColor
                border.width: 1
                border.color: Qt.rgba(0, 0, 0, 0.12)
                scale: swatch.hovered ? 1.06 : 1
                Behavior on scale { NumberAnimation { duration: 100 } }
            }
        }
        contentItem: Item {}
    }
    // Choice tile with a drawing and a label (mode and theme cards)
    component Tile: AbstractButton {
        id: tile
        property bool selected: false
        default property alias drawing: drawingArea.data
        hoverEnabled: true
        focusPolicy: Qt.TabFocus
        implicitHeight: 118
        Accessible.name: text
        Accessible.role: Accessible.RadioButton
        Accessible.checked: selected
        background: Rectangle {
            radius: theme.radiusLg + 2
            color: tile.hovered ? view.pal.surfaceHover : "transparent"
            border.width: tile.selected || tile.visualFocus ? 2 : 1
            border.color: tile.selected ? view.pal.accent : tile.visualFocus ? view.pal.focusRing : view.pal.border
        }
        contentItem: ColumnLayout {
            spacing: 8
            Item {
                id: drawingArea
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.margins: 8
                Layout.bottomMargin: 0
            }
            RowLayout {
                Layout.leftMargin: 10
                Layout.rightMargin: 10
                Layout.bottomMargin: 8
                spacing: 6
                Text {
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    text: tile.text
                    font: tile.selected ? theme.bodyStrongFont : theme.bodyFont
                    color: view.pal.cardText
                    elide: Text.ElideRight
                }
                ModernIcon { visible: tile.selected; name: "check"; size: 14; color: view.pal.accent }
            }
        }
    }
    // Miniature window in the given colors: sidebar, list with rows, details with a card
    component Miniature: Rectangle {
        id: mini
        property color sidebarColor
        property color listColor
        property color detailsColor
        property color cardColor
        property color accentColor: view.appearance.accentColor
        anchors.fill: parent
        radius: theme.radiusMd
        clip: true
        color: listColor
        border.width: 1
        border.color: Qt.rgba(0, 0, 0, 0.12)
        Rectangle {
            id: miniSidebar
            width: parent.width * 0.26
            height: parent.height
            radius: mini.radius
            color: mini.sidebarColor
            Rectangle { anchors.right: parent.right; width: mini.radius; height: parent.height; color: mini.sidebarColor }
            Column {
                x: 5
                y: 7
                spacing: 4
                Repeater {
                    model: 4
                    delegate: Rectangle {
                        required property int index
                        width: miniSidebar.width - 10
                        height: 5
                        radius: 2.5
                        color: index === 0 ? Qt.rgba(mini.accentColor.r, mini.accentColor.g, mini.accentColor.b, 0.55)
                                           : view.ink(mini.sidebarColor, 0.18)
                    }
                }
            }
        }
        Column {
            x: miniSidebar.width + 5
            y: 7
            spacing: 5
            Repeater {
                model: 4
                delegate: Row {
                    required property int index
                    spacing: 4
                    Rectangle {
                        width: 8
                        height: 8
                        radius: 4
                        color: index === 1 ? mini.accentColor : view.ink(mini.listColor, 0.16)
                    }
                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        width: mini.width * 0.18
                        height: 4
                        radius: 2
                        color: view.ink(mini.listColor, index === 1 ? 0.45 : 0.22)
                    }
                }
            }
        }
        Rectangle {
            x: parent.width * 0.6
            width: parent.width * 0.4
            height: parent.height
            color: mini.detailsColor
            Rectangle { width: 1; height: parent.height; color: view.ink(mini.listColor, 0.08) }
            Rectangle {
                x: 6
                y: 8
                width: parent.width - 12
                height: parent.height * 0.42
                radius: 3
                color: mini.cardColor
                border.width: 1
                border.color: view.ink(mini.detailsColor, 0.08)
                Column {
                    x: 5
                    y: 5
                    spacing: 4
                    Rectangle { width: mini.width * 0.18; height: 3; radius: 1.5; color: view.ink(mini.cardColor, 0.35) }
                    Rectangle { width: mini.width * 0.12; height: 3; radius: 1.5; color: view.ink(mini.cardColor, 0.2) }
                }
            }
            Rectangle {
                x: 6
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 8
                width: parent.width * 0.42
                height: 8
                radius: 4
                color: mini.accentColor
            }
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
                objectName: "modernQuickAppearanceReset"
                text: qsTr("Reset")
                iconName: "reset"
                pal: view.pal
                onClicked: view.appearance.resetToDefaults()
            }
            Text {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                text: qsTr("Appearance")
                font: theme.bodyStrongFont
                color: view.pal.textSecondary
            }
            TextButton {
                objectName: "modernQuickAppearanceDone"
                text: qsTr("Done")
                iconName: "check"
                primary: true
                pal: view.pal
                onClicked: view.appearance.close()
            }
        }
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: view.pal.border }
    }

    // ---- Studio: the mock-up, live
    Item {
        id: studio
        objectName: "modernQuickAppearanceStudio"
        visible: view.wide
        anchors.top: topBar.bottom
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        width: view.width - view.settingsWidth

        RowLayout {
            id: studioHeader
            x: 24
            y: 16
            width: parent.width - 36
            spacing: 12
            Segmented {
                objectName: "modernQuickAppearanceScene"
                pal: view.pal
                value: view.scene
                options: [{ value: "main", label: qsTr("Main window") }, { value: "editor", label: qsTr("Editing an entry") }]
                onActivated: (v) => view.scene = v
            }
            Text {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignRight
                elide: Text.ElideRight
                text: qsTr("Click any part of the preview to change it")
                font: theme.captionFont
                color: view.pal.textSecondary
            }
        }
        ThemePreview {
            objectName: "modernQuickAppearanceMock"
            anchors.top: studioHeader.bottom
            anchors.topMargin: 14
            anchors.left: parent.left
            anchors.leftMargin: 24
            anchors.right: parent.right
            anchors.rightMargin: 12
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 24
            radius: theme.radiusLg + 2
            color: "transparent"
            captioned: false
            interactive: true
            scene: view.scene
            onPicked: (target) => view.focusControl(target)
        }
    }
    Rectangle {
        visible: view.wide
        anchors.top: topBar.bottom
        anchors.bottom: parent.bottom
        x: flick.x - 1
        width: 1
        color: view.pal.border
    }

    Flickable {
        id: flick
        objectName: "modernQuickAppearanceFlick"
        anchors.top: topBar.bottom
        anchors.bottom: parent.bottom
        x: view.wide ? view.width - view.settingsWidth : 0
        width: view.wide ? view.settingsWidth : view.width
        contentHeight: content.implicitHeight + 40
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        Behavior on contentY { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

        ColumnLayout {
            id: content
            x: Math.max(20, (flick.width - width) / 2)
            y: 20
            width: Math.min(flick.width - 40, 720)
            spacing: 14

            Caption {
                text: qsTr("Changes apply immediately. Text contrast is always kept readable.")
            }

            // What is being styled: every database, or only the one that is open (kept inside its file)
            Card {
                objectName: "modernQuickAppearanceScope"
                visible: view.appearance.databaseAvailable
                title: qsTr("Applies to")
                subtitle: view.appearance.databaseScope
                          ? qsTr("Only this database. Its style is saved inside the database file and follows it to other computers.")
                          : qsTr("Every database that has no style of its own.")
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    Segmented {
                        objectName: "modernQuickAppearanceScopeChoice"
                        pal: view.pal
                        value: view.appearance.databaseScope ? "database" : "application"
                        options: [{ value: "application", label: qsTr("All databases") },
                                  { value: "database", label: qsTr("Only this database") }]
                        onActivated: (v) => view.appearance.databaseScope = (v === "database")
                    }
                    Item { Layout.fillWidth: true }
                    TextButton {
                        objectName: "modernQuickAppearanceScopeRemove"
                        visible: view.appearance.databaseHasStyle
                        text: qsTr("Remove this database's style")
                        iconName: "trash"
                        pal: view.pal
                        onClicked: { view.appearance.removeDatabaseStyle(); view.appearance.databaseScope = false }
                    }
                }
            }

            // Live preview with synthetic entries: shows density, avatars, the second line and corners
            Rectangle {
                visible: !view.wide
                Layout.fillWidth: true
                implicitHeight: 290
                radius: theme.radiusLg + 2
                clip: true
                color: theme.main.sidebar
                border.width: 1
                border.color: view.pal.border
                ThemePreview { anchors.fill: parent; anchors.margins: 1 }
            }

            Card {
                key: "mode"
                title: qsTr("Mode")
                subtitle: qsTr("Light and dark colors are customized separately; changes apply to the mode in use.")
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    Repeater {
                        model: [{ value: "auto", label: view.appearance.databaseScope ? qsTr("As the application") : qsTr("System") }, { value: "light", label: qsTr("Light") },
                                { value: "dark", label: qsTr("Dark") }]
                        delegate: Tile {
                            id: modeTile
                            required property var modelData
                            objectName: "modernQuickAppearanceMode_" + modelData.value
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            text: modelData.label
                            selected: view.appearance.mode === modelData.value
                            onClicked: view.appearance.setMode(modelData.value)
                            Item {
                                anchors.fill: parent
                                // System: half light, half dark
                                Item {
                                    id: lightHalf
                                    anchors.fill: parent
                                    anchors.rightMargin: modeTile.modelData.value === "auto" ? parent.width / 2 : 0
                                    visible: modeTile.modelData.value !== "dark"
                                    clip: true
                                    Miniature {
                                        width: modeTile.width - 16
                                        anchors.fill: undefined
                                        height: parent.height
                                        sidebarColor: "#eef0f3"
                                        listColor: "#ffffff"
                                        detailsColor: "#fafafa"
                                        cardColor: "#ffffff"
                                    }
                                }
                                Item {
                                    anchors.fill: parent
                                    anchors.leftMargin: modeTile.modelData.value === "auto" ? parent.width / 2 : 0
                                    visible: modeTile.modelData.value !== "light"
                                    clip: true
                                    Miniature {
                                        x: modeTile.modelData.value === "auto" ? -parent.x : 0
                                        width: modeTile.width - 16
                                        anchors.fill: undefined
                                        height: parent.height
                                        sidebarColor: "#1c1c1f"
                                        listColor: "#161618"
                                        detailsColor: "#19191b"
                                        cardColor: "#232326"
                                    }
                                }
                            }
                        }
                    }
                }
            }

            Card {
                objectName: "modernQuickAppearanceThemes"
                key: "theme"
                title: qsTr("Theme")
                subtitle: view.appearance.editingDark ? qsTr("Colors for dark mode") : qsTr("Colors for light mode")
                GridLayout {
                    Layout.fillWidth: true
                    columns: content.width > 560 ? 3 : 2
                    columnSpacing: 10
                    rowSpacing: 10
                    Repeater {
                        model: view.appearance.palettePresets
                        delegate: Tile {
                            id: themeTile
                            required property var modelData
                            objectName: "modernQuickAppearanceTheme_" + modelData.id
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            text: modelData.name
                            selected: view.appearance.palette === modelData.id
                            onClicked: view.appearance.applyPalette(modelData.id)
                            Miniature {
                                sidebarColor: themeTile.modelData.swatches[0]
                                listColor: themeTile.modelData.swatches[1]
                                detailsColor: themeTile.modelData.swatches[2]
                                cardColor: themeTile.modelData.swatches[3]
                            }
                        }
                    }
                    // Colors changed by hand or generated: shown as the selected "Custom" theme
                    Tile {
                        objectName: "modernQuickAppearanceTheme_custom"
                        visible: view.appearance.palette.length === 0
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        text: qsTr("Custom")
                        selected: true
                        onClicked: customColors.expanded = true
                        Miniature {
                            sidebarColor: theme.sidebar.background
                            listColor: theme.list.background
                            detailsColor: theme.details.background
                            cardColor: theme.details.surface
                        }
                    }
                }
            }

            Card {
                key: "accent"
                title: qsTr("Accent color")
                subtitle: qsTr("Buttons, selection and links.")
                Flow {
                    Layout.fillWidth: true
                    spacing: 6
                    Repeater {
                        model: view.appearance.accentPresets
                        delegate: Swatch {
                            required property var modelData
                            objectName: "modernQuickAppearanceAccent_" + modelData.id
                            swatchColor: modelData.color
                            selected: !view.appearance.customAccent && view.appearance.accent === modelData.id
                            text: modelData.name
                            onClicked: view.appearance.setAccent(modelData.id)
                        }
                    }
                    Swatch {
                        objectName: "modernQuickAppearanceCustomAccent"
                        swatchColor: view.appearance.customAccent ? view.appearance.accentColor : view.pal.surfaceHover
                        selected: view.appearance.customAccent
                        text: qsTr("Custom accent…")
                        contentItem: Text {
                            textFormat: Text.PlainText
                            text: "+"
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                            color: view.appearance.customAccent ? view.ink(view.appearance.accentColor, 0.9) : view.pal.cardTextSecondary
                            font.pixelSize: 16
                        }
                        onClicked: {
                            const c = view.appearance.pickColor(view.appearance.accentColor, qsTr("Accent color"))
                            if (c.valid) view.appearance.setCustomAccent(c)
                        }
                    }
                }
            }

            Card {
                key: "layout"
                title: qsTr("Layout")
                GridLayout {
                    Layout.fillWidth: true
                    columns: 2
                    rowSpacing: 12
                    columnSpacing: 12
                    // A preference of the window, not of the theme: the same for every database
                    Text { textFormat: Text.PlainText; text: qsTr("Open databases"); font: theme.bodyFont; color: view.pal.cardText; Layout.fillWidth: true }
                    Segmented {
                        objectName: "modernQuickAppearanceDatabases"
                        pal: view.pal
                        value: chrome.databaseTabs ? "tabs" : "menu"
                        options: [{ value: "menu", label: qsTr("Menu") }, { value: "tabs", label: qsTr("Tabs") }]
                        onActivated: (v) => chrome.databaseTabs = (v === "tabs")
                    }
                    Text { textFormat: Text.PlainText; text: qsTr("Include subgroups"); font: theme.bodyFont; color: view.pal.cardText; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                    Toggle {
                        objectName: "modernQuickAppearanceSubgroups"
                        Layout.alignment: Qt.AlignRight
                        pal: view.pal
                        checked: chrome.includeSubgroups
                        Accessible.name: qsTr("A group lists the entries of its subgroups too")
                        onToggled: chrome.includeSubgroups = checked
                    }
                    Text { textFormat: Text.PlainText; text: qsTr("Density"); font: theme.bodyFont; color: view.pal.cardText; Layout.fillWidth: true }
                    Segmented {
                        objectName: "modernQuickAppearanceDensity"
                        pal: view.pal
                        value: view.appearance.density
                        options: [{ value: "compact", label: qsTr("Compact") }, { value: "comfortable", label: qsTr("Comfortable") },
                                  { value: "spacious", label: qsTr("Spacious") }]
                        onActivated: (v) => view.appearance.setDensity(v)
                    }
                    Text { textFormat: Text.PlainText; text: qsTr("Corners"); font: theme.bodyFont; color: view.pal.cardText; Layout.fillWidth: true }
                    Segmented {
                        objectName: "modernQuickAppearanceCorners"
                        pal: view.pal
                        value: view.appearance.corners
                        options: [{ value: "square", label: qsTr("Square") }, { value: "default", label: qsTr("Default") },
                                  { value: "round", label: qsTr("Round") }]
                        onActivated: (v) => view.appearance.setCorners(v)
                    }
                    Text { textFormat: Text.PlainText; text: qsTr("Entry icons"); font: theme.bodyFont; color: view.pal.cardText; Layout.fillWidth: true }
                    Segmented {
                        objectName: "modernQuickAppearanceAvatars"
                        pal: view.pal
                        value: view.appearance.avatarStyle
                        options: [{ value: "initials", label: qsTr("Initials") }, { value: "icons", label: qsTr("Icons") }]
                        onActivated: (v) => view.appearance.setAvatarStyle(v)
                    }
                    Text { textFormat: Text.PlainText; text: qsTr("Username under the title"); font: theme.bodyFont; color: view.pal.cardText; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                    Toggle {
                        objectName: "modernQuickAppearanceSecondaryLine"
                        text: qsTr("Username under the title")
                        pal: view.pal
                        checked: view.appearance.secondaryLine
                        onToggled: view.appearance.setSecondaryLine(checked)
                    }
                }
            }

            Card {
                objectName: "modernQuickAppearanceTags"
                key: "tags"
                title: qsTr("Tags")
                subtitle: qsTr("Right-click a tag in the sidebar to give it its own color. Tag colors are saved in the database.")
                GridLayout {
                    Layout.fillWidth: true
                    columns: 2
                    rowSpacing: 12
                    columnSpacing: 12
                    Text { textFormat: Text.PlainText; text: qsTr("Style"); font: theme.bodyFont; color: view.pal.cardText; Layout.fillWidth: true }
                    Segmented {
                        objectName: "modernQuickAppearanceTagStyle"
                        pal: view.pal
                        value: view.appearance.tagStyle
                        options: [{ value: "subtle", label: qsTr("Subtle") }, { value: "filled", label: qsTr("Filled") },
                                  { value: "outline", label: qsTr("Outline") }]
                        onActivated: (v) => view.appearance.setTagStyle(v)
                    }
                    Text { textFormat: Text.PlainText; text: qsTr("Tags without a color"); font: theme.bodyFont; color: view.pal.cardText; Layout.fillWidth: true }
                    Segmented {
                        objectName: "modernQuickAppearanceTagTint"
                        pal: view.pal
                        value: view.appearance.tagTint
                        options: [{ value: "neutral", label: qsTr("Gray") }, { value: "accent", label: qsTr("Accent") }]
                        onActivated: (v) => view.appearance.setTagTint(v)
                    }
                }
                // Sample: the database's own tags when it has some, otherwise examples
                Flow {
                    Layout.fillWidth: true
                    spacing: 6
                    Repeater {
                        model: {
                            const own = Object.keys(kpxc.tagColors)
                            const examples = [qsTr("Work"), qsTr("Personal"), qsTr("Finance"), qsTr("Shared")]
                            return own.concat(examples).slice(0, 6)
                        }
                        delegate: TagChip {
                            required property string modelData
                            text: modelData
                            pal: view.pal
                        }
                    }
                }
            }

            Section {
                id: customColors
                objectName: "modernQuickAppearanceCustomize"
                iconName: "palette"
                title: qsTr("Customize colors")
                summary: view.appearance.editingDark ? qsTr("Generate a palette, or pick the color of each area in dark mode")
                                                     : qsTr("Generate a palette, or pick the color of each area in light mode")
                pal: view.pal

                ColumnLayout {
                    width: parent ? parent.width : 0
                    spacing: 12

                    // Generator
                    Text { textFormat: Text.PlainText; text: qsTr("Generate from a color"); font: theme.bodyStrongFont; color: view.pal.cardText }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 6
                        Repeater {
                            model: view.tints
                            delegate: Swatch {
                                required property string modelData
                                swatchColor: modelData
                                selected: Qt.colorEqual(view.tint, modelData)
                                text: modelData
                                onClicked: view.tint = modelData
                            }
                        }
                        Swatch {
                            swatchColor: view.tint
                            text: qsTr("Other color…")
                            contentItem: Text { textFormat: Text.PlainText; text: "+"; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; color: view.ink(view.tint, 0.9); font.pixelSize: 16 }
                            onClicked: {
                                const c = view.appearance.pickColor(view.tint, qsTr("Tint"))
                                if (c.valid) view.tint = c
                            }
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        Text { textFormat: Text.PlainText; text: qsTr("Subtle"); font: theme.captionFont; color: view.pal.cardTextSecondary }
                        Slider {
                            id: intensitySlider
                            objectName: "modernQuickAppearanceIntensity"
                            Layout.fillWidth: true
                            from: 0
                            to: 1
                            value: view.intensity
                            onMoved: view.intensity = value
                            Accessible.name: qsTr("Tint intensity")
                            background: Rectangle {
                                x: intensitySlider.leftPadding
                                y: intensitySlider.topPadding + intensitySlider.availableHeight / 2 - height / 2
                                width: intensitySlider.availableWidth
                                height: 4
                                radius: 2
                                color: view.pal.border
                                Rectangle { width: intensitySlider.visualPosition * parent.width; height: parent.height; radius: 2; color: view.tint }
                            }
                            handle: Rectangle {
                                x: intensitySlider.leftPadding + intensitySlider.visualPosition * (intensitySlider.availableWidth - width)
                                y: intensitySlider.topPadding + intensitySlider.availableHeight / 2 - height / 2
                                width: 18
                                height: 18
                                radius: 9
                                color: view.pal.surface
                                border.width: 2
                                border.color: intensitySlider.visualFocus ? view.pal.focusRing : view.tint
                            }
                        }
                        Text { textFormat: Text.PlainText; text: qsTr("Vivid"); font: theme.captionFont; color: view.pal.cardTextSecondary }
                        TextButton {
                            objectName: "modernQuickAppearanceGenerate"
                            text: qsTr("Generate")
                            iconName: "dice"
                            pal: view.pal
                            onClicked: view.appearance.generate(view.tint, view.intensity)
                        }
                    }
                    Caption { text: qsTr("Creates matching light and dark palettes.") }

                    Rectangle { Layout.fillWidth: true; height: 1; color: view.pal.border }

                    // Areas
                    Text {
                        textFormat: Text.PlainText
                        text: view.appearance.editingDark ? qsTr("Areas in dark mode") : qsTr("Areas in light mode")
                        font: theme.bodyStrongFont
                        color: view.pal.cardText
                    }
                    Column {
                        id: areaRows
                        Layout.fillWidth: true
                        Repeater {
                            model: view.appearance.areas
                            delegate: Item {
                                id: areaRow
                                required property var modelData
                                width: parent ? parent.width : 0
                                height: 44
                                // Pointed at from the mock-up
                                Rectangle {
                                    anchors.fill: parent
                                    anchors.leftMargin: -8
                                    anchors.rightMargin: -8
                                    visible: view.flash === "area:" + areaRow.modelData.id
                                    radius: theme.radiusMd
                                    color: "transparent"
                                    border.width: 2
                                    border.color: view.pal.focusRing
                                }
                                Rectangle {
                                    id: chip
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: 26
                                    height: 26
                                    radius: 7
                                    color: areaRow.modelData.color
                                    border.width: 1
                                    border.color: Qt.rgba(0, 0, 0, 0.14)
                                }
                                Column {
                                    anchors.left: chip.right
                                    anchors.leftMargin: 12
                                    anchors.verticalCenter: parent.verticalCenter
                                    Text { textFormat: Text.PlainText; text: areaRow.modelData.name; font: theme.bodyFont; color: view.pal.cardText }
                                    Text {
                                        textFormat: Text.PlainText
                                        text: areaRow.modelData.custom ? String(areaRow.modelData.color).toUpperCase() : qsTr("Automatic")
                                        font: theme.captionFont
                                        color: view.pal.cardTextSecondary
                                    }
                                }
                                Row {
                                    anchors.right: parent.right
                                    anchors.verticalCenter: parent.verticalCenter
                                    IconButton {
                                        visible: areaRow.modelData.custom
                                        iconName: "reset"
                                        text: qsTr("Automatic color")
                                        pal: view.pal
                                        onClicked: view.appearance.resetArea(areaRow.modelData.id)
                                    }
                                    IconButton {
                                        objectName: "modernQuickAppearanceArea_" + areaRow.modelData.id
                                        iconName: "palette"
                                        text: qsTr("Choose color for %1").arg(areaRow.modelData.name)
                                        pal: view.pal
                                        onClicked: {
                                            const c = view.appearance.pickColor(areaRow.modelData.color, areaRow.modelData.name)
                                            if (c.valid) view.appearance.setAreaColor(areaRow.modelData.id, c)
                                        }
                                    }
                                }
                            }
                        }
                    }

                    Rectangle { Layout.fillWidth: true; height: 1; color: view.pal.border }

                    // Contrast report
                    Text { textFormat: Text.PlainText; text: qsTr("Contrast"); font: theme.bodyStrongFont; color: view.pal.cardText }
                    Column {
                        objectName: "modernQuickAppearanceContrast"
                        Layout.fillWidth: true
                        Repeater {
                            model: view.appearance.contrast
                            delegate: Item {
                                required property var modelData
                                width: parent ? parent.width : 0
                                height: 32
                                Rectangle {
                                    id: sample
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: 34
                                    height: 22
                                    radius: 5
                                    color: modelData.background
                                    border.width: 1
                                    border.color: Qt.rgba(0, 0, 0, 0.10)
                                    Text { textFormat: Text.PlainText; anchors.centerIn: parent; text: "Aa"; font: theme.captionFont; color: modelData.foreground }
                                }
                                Text {
                                    textFormat: Text.PlainText
                                    anchors.left: sample.right
                                    anchors.leftMargin: 10
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: modelData.label
                                    font: theme.bodyFont
                                    color: view.pal.cardText
                                }
                                Text {
                                    textFormat: Text.PlainText
                                    anchors.right: parent.right
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: modelData.ratio.toFixed(1) + ":1  " + (modelData.pass ? "✓" : "!")
                                    font: theme.bodyStrongFont
                                    color: modelData.pass ? view.pal.success : view.pal.warning
                                }
                            }
                        }
                    }
                }
            }

            Card {
                title: qsTr("Theme file")
                subtitle: qsTr("Theme files only contain colors and layout settings. They never contain database data.")
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: 34
                        radius: theme.radiusMd
                        color: view.pal.background
                        border.width: 1
                        border.color: view.pal.border
                        PlainInput {
                            objectName: "modernQuickAppearanceThemeName"
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            pal: view.pal
                            text: view.appearance.themeName
                            placeholderText: qsTr("Theme name")
                            maximumLength: 64
                            Accessible.name: qsTr("Theme name")
                            onTextEdited: view.appearance.themeName = text
                        }
                    }
                    TextButton { visible: !view.appearance.databaseScope; text: qsTr("Import…"); pal: view.pal; onClicked: view.appearance.importTheme() }
                    TextButton { visible: !view.appearance.databaseScope; text: qsTr("Export…"); pal: view.pal; onClicked: view.appearance.exportTheme() }
                }
                Caption {
                    visible: view.appearance.message.length > 0
                    text: view.appearance.message
                    color: view.pal.success
                }
            }
        }
    }

    component Caption: Text {
        textFormat: Text.PlainText
        Layout.fillWidth: true
        font: theme.captionFont
        color: view.pal.cardTextSecondary
        wrapMode: Text.WordWrap
    }
}
