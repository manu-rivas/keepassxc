// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickBridge for the contract.

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Theme editor: start from a palette or generate one, pick the accent, fine-tune each area, adjust shape,
// check contrast, and share the result as a theme file. Changes apply immediately to the whole window.
Rectangle {
    id: editorRoot
    objectName: "modernQuickThemeEditorRoot"
    readonly property var pal: theme.main
    color: pal.background

    readonly property var tints: ["#7a7a80", "#3d7bd9", "#0e9f6e", "#7b5cd6", "#d9467a", "#d97a2b", "#1f9bb0", "#a08a5c"]
    property color tint: tints[1]
    property real intensity: 0.5

    component SectionTitle: Text {
        Layout.fillWidth: true
        Layout.topMargin: 10
        font: theme.sectionFont
        color: editorRoot.pal.textTertiary
    }
    component Swatch: AbstractButton {
        id: swatch
        property color swatchColor
        property bool selected: false
        implicitWidth: 30
        implicitHeight: 30
        hoverEnabled: true
        focusPolicy: Qt.TabFocus
        Accessible.name: text
        ToolTip.visible: hovered && text.length > 0
        ToolTip.delay: 500
        ToolTip.text: text
        background: Rectangle {
            radius: width / 2
            color: swatch.swatchColor
            border.width: swatch.selected || swatch.visualFocus ? 3 : 1
            border.color: swatch.selected || swatch.visualFocus ? editorRoot.pal.textPrimary
                                                                : Qt.rgba(0, 0, 0, 0.12)
            scale: swatch.hovered ? 1.08 : 1
            Behavior on scale { NumberAnimation { duration: 100 } }
        }
        contentItem: Item {}
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // ---------------- Controls
        Rectangle {
            Layout.preferredWidth: 420
            Layout.fillHeight: true
            color: editorRoot.pal.sidebar

            Flickable {
                id: controls
                anchors.fill: parent
                anchors.bottomMargin: footer.height
                contentHeight: controlColumn.implicitHeight + 40
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                ColumnLayout {
                    id: controlColumn
                    x: 24
                    y: 20
                    width: controls.width - 48
                    spacing: 10

                    Text {
                        text: qsTr("Theme Editor")
                        font: theme.headlineFont
                        color: editorRoot.pal.textPrimary
                    }
                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Changes apply immediately. Text contrast is always kept readable.")
                        font: theme.captionFont
                        color: editorRoot.pal.textSecondary
                        wrapMode: Text.WordWrap
                    }

                    // Mode
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.topMargin: 6
                        Text { Layout.fillWidth: true; text: qsTr("Editing"); font: theme.bodyStrongFont; color: editorRoot.pal.textPrimary }
                        Segmented {
                            objectName: "modernThemeMode"
                            pal: editorRoot.pal
                            value: themeEditor.editingDark ? "dark" : "light"
                            options: [{ value: "light", label: qsTr("Light") }, { value: "dark", label: qsTr("Dark") }]
                            onActivated: (v) => themeEditor.setEditingDark(v === "dark")
                        }
                    }

                    // Palettes
                    SectionTitle { text: qsTr("Start from").toUpperCase() }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 8
                        Repeater {
                            model: themeEditor.palettePresets
                            delegate: AbstractButton {
                                id: paletteCard
                                required property var modelData
                                readonly property bool active: themeEditor.palette === modelData.id
                                width: (controlColumn.width - 16) / 3
                                height: 64
                                hoverEnabled: true
                                focusPolicy: Qt.TabFocus
                                text: modelData.name
                                Accessible.name: text
                                onClicked: themeEditor.applyPalette(modelData.id)
                                background: Rectangle {
                                    radius: theme.radiusLg
                                    color: editorRoot.pal.content
                                    border.width: paletteCard.active || paletteCard.visualFocus ? 2 : 1
                                    border.color: paletteCard.active ? editorRoot.pal.accent
                                                : paletteCard.visualFocus ? editorRoot.pal.focusRing : editorRoot.pal.border
                                }
                                contentItem: Column {
                                    spacing: 6
                                    padding: 8
                                    Row {
                                        spacing: 3
                                        Repeater {
                                            model: paletteCard.modelData.swatches
                                            delegate: Rectangle {
                                                required property var modelData
                                                width: 18
                                                height: 18
                                                radius: 5
                                                color: modelData
                                                border.width: 1
                                                border.color: Qt.rgba(0, 0, 0, 0.10)
                                            }
                                        }
                                    }
                                    Text {
                                        text: paletteCard.text
                                        font: theme.captionFont
                                        color: editorRoot.pal.textPrimary
                                    }
                                }
                            }
                        }
                    }

                    // Generator
                    SectionTitle { text: qsTr("Generate from a color").toUpperCase() }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 8
                        Repeater {
                            model: editorRoot.tints
                            delegate: Swatch {
                                required property string modelData
                                swatchColor: modelData
                                selected: Qt.colorEqual(editorRoot.tint, modelData)
                                text: modelData
                                onClicked: editorRoot.tint = modelData
                            }
                        }
                        Swatch {
                            swatchColor: editorRoot.tint
                            text: qsTr("Other color…")
                            contentItem: Text { text: "+"; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; color: "white"; font.pixelSize: 16 }
                            onClicked: {
                                const c = themeEditor.pickColor(editorRoot.tint, qsTr("Tint"))
                                if (c.valid) editorRoot.tint = c
                            }
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        Text { text: qsTr("Subtle"); font: theme.captionFont; color: editorRoot.pal.textSecondary }
                        Slider {
                            id: intensitySlider
                            objectName: "modernThemeIntensity"
                            Layout.fillWidth: true
                            from: 0
                            to: 1
                            value: editorRoot.intensity
                            onMoved: editorRoot.intensity = value
                            Accessible.name: qsTr("Tint intensity")
                            background: Rectangle {
                                x: intensitySlider.leftPadding
                                y: intensitySlider.topPadding + intensitySlider.availableHeight / 2 - height / 2
                                width: intensitySlider.availableWidth
                                height: 4
                                radius: 2
                                color: editorRoot.pal.borderStrong
                                Rectangle {
                                    width: intensitySlider.visualPosition * parent.width
                                    height: parent.height
                                    radius: 2
                                    color: editorRoot.tint
                                }
                            }
                            handle: Rectangle {
                                x: intensitySlider.leftPadding + intensitySlider.visualPosition * (intensitySlider.availableWidth - width)
                                y: intensitySlider.topPadding + intensitySlider.availableHeight / 2 - height / 2
                                width: 18
                                height: 18
                                radius: 9
                                color: "white"
                                border.width: intensitySlider.visualFocus ? 3 : 1
                                border.color: intensitySlider.visualFocus ? editorRoot.pal.focusRing : editorRoot.pal.borderStrong
                            }
                        }
                        Text { text: qsTr("Vivid"); font: theme.captionFont; color: editorRoot.pal.textSecondary }
                    }
                    TextButton {
                        objectName: "modernThemeGenerate"
                        text: qsTr("Generate light and dark palettes")
                        iconName: "dice"
                        pal: editorRoot.pal
                        onClicked: themeEditor.generate(editorRoot.tint, editorRoot.intensity)
                    }

                    // Accent
                    SectionTitle { text: qsTr("Accent").toUpperCase() }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 8
                        Repeater {
                            model: themeEditor.accentPresets
                            delegate: Swatch {
                                required property var modelData
                                swatchColor: modelData.color
                                selected: !themeEditor.customAccent && themeEditor.accent === modelData.id
                                text: modelData.name
                                onClicked: themeEditor.setAccent(modelData.id)
                            }
                        }
                        Swatch {
                            objectName: "modernThemeCustomAccent"
                            swatchColor: themeEditor.customAccent ? themeEditor.accentColor : editorRoot.pal.surfaceHover
                            selected: themeEditor.customAccent
                            text: qsTr("Custom accent…")
                            contentItem: Text {
                                text: "+"
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                                color: themeEditor.customAccent ? "white" : editorRoot.pal.textSecondary
                                font.pixelSize: 16
                            }
                            onClicked: {
                                const c = themeEditor.pickColor(themeEditor.accentColor, qsTr("Accent color"))
                                if (c.valid) themeEditor.setCustomAccent(c)
                            }
                        }
                    }

                    // Areas
                    SectionTitle { text: (themeEditor.editingDark ? qsTr("Areas in dark mode") : qsTr("Areas in light mode")).toUpperCase() }
                    Rectangle {
                        Layout.fillWidth: true
                        radius: theme.radiusLg
                        color: editorRoot.pal.content
                        border.width: 1
                        border.color: editorRoot.pal.border
                        implicitHeight: areaColumn.implicitHeight
                        Column {
                            id: areaColumn
                            width: parent.width
                            Repeater {
                                model: themeEditor.areas
                                delegate: Item {
                                    id: areaRow
                                    required property var modelData
                                    required property int index
                                    width: areaColumn.width
                                    height: 48
                                    Rectangle {
                                        id: chip
                                        x: 14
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
                                        Text { text: areaRow.modelData.name; font: theme.bodyFont; color: editorRoot.pal.textPrimary }
                                        Text {
                                            text: areaRow.modelData.custom ? String(areaRow.modelData.color).toUpperCase() : qsTr("Automatic")
                                            font: theme.captionFont
                                            color: editorRoot.pal.textSecondary
                                        }
                                    }
                                    Row {
                                        anchors.right: parent.right
                                        anchors.rightMargin: 8
                                        anchors.verticalCenter: parent.verticalCenter
                                        IconButton {
                                            visible: areaRow.modelData.custom
                                            iconName: "reset"
                                            text: qsTr("Automatic color")
                                            pal: editorRoot.pal
                                            onClicked: themeEditor.resetArea(areaRow.modelData.id)
                                        }
                                        IconButton {
                                            iconName: "palette"
                                            text: qsTr("Choose color for %1").arg(areaRow.modelData.name)
                                            pal: editorRoot.pal
                                            onClicked: {
                                                const c = themeEditor.pickColor(areaRow.modelData.color, areaRow.modelData.name)
                                                if (c.valid) themeEditor.setAreaColor(areaRow.modelData.id, c)
                                            }
                                        }
                                    }
                                    Rectangle {
                                        visible: areaRow.index < themeEditor.areas.length - 1
                                        anchors.bottom: parent.bottom
                                        x: 52
                                        width: parent.width - 52
                                        height: 1
                                        color: editorRoot.pal.border
                                    }
                                }
                            }
                        }
                    }

                    // Shape
                    SectionTitle { text: qsTr("Shape and density").toUpperCase() }
                    GridLayout {
                        Layout.fillWidth: true
                        columns: 2
                        rowSpacing: 10
                        columnSpacing: 12
                        Text { text: qsTr("Density"); font: theme.bodyFont; color: editorRoot.pal.textPrimary; Layout.fillWidth: true }
                        Segmented {
                            objectName: "modernThemeDensity"
                            pal: editorRoot.pal
                            value: themeEditor.density
                            options: [{ value: "compact", label: qsTr("Compact") }, { value: "comfortable", label: qsTr("Comfortable") },
                                      { value: "spacious", label: qsTr("Spacious") }]
                            onActivated: (v) => themeEditor.setDensity(v)
                        }
                        Text { text: qsTr("Corners"); font: theme.bodyFont; color: editorRoot.pal.textPrimary; Layout.fillWidth: true }
                        Segmented {
                            pal: editorRoot.pal
                            value: themeEditor.corners
                            options: [{ value: "square", label: qsTr("Square") }, { value: "default", label: qsTr("Default") },
                                      { value: "round", label: qsTr("Round") }]
                            onActivated: (v) => themeEditor.setCorners(v)
                        }
                        Text { text: qsTr("Avatars"); font: theme.bodyFont; color: editorRoot.pal.textPrimary; Layout.fillWidth: true }
                        Segmented {
                            pal: editorRoot.pal
                            value: themeEditor.avatarStyle
                            options: [{ value: "initials", label: qsTr("Initials") }, { value: "icons", label: qsTr("Icons") }]
                            onActivated: (v) => themeEditor.setAvatarStyle(v)
                        }
                        Text { text: qsTr("Second line in the list"); font: theme.bodyFont; color: editorRoot.pal.textPrimary; Layout.fillWidth: true }
                        Toggle {
                            text: qsTr("Second line in the list")
                            pal: editorRoot.pal
                            checked: themeEditor.secondaryLine
                            onToggled: themeEditor.setSecondaryLine(checked)
                        }
                    }

                    // Contrast report
                    SectionTitle { text: qsTr("Contrast").toUpperCase() }
                    Rectangle {
                        objectName: "modernThemeContrast"
                        Layout.fillWidth: true
                        radius: theme.radiusLg
                        color: editorRoot.pal.content
                        border.width: 1
                        border.color: editorRoot.pal.border
                        implicitHeight: contrastColumn.implicitHeight + 12
                        Column {
                            id: contrastColumn
                            y: 6
                            width: parent.width
                            Repeater {
                                model: themeEditor.contrast
                                delegate: Item {
                                    required property var modelData
                                    width: contrastColumn.width
                                    height: 32
                                    Rectangle {
                                        id: sample
                                        x: 14
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: 34
                                        height: 22
                                        radius: 5
                                        color: modelData.background
                                        border.width: 1
                                        border.color: Qt.rgba(0, 0, 0, 0.10)
                                        Text { anchors.centerIn: parent; text: "Aa"; font: theme.captionFont; color: modelData.foreground }
                                    }
                                    Text {
                                        anchors.left: sample.right
                                        anchors.leftMargin: 10
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: modelData.label
                                        font: theme.bodyFont
                                        color: editorRoot.pal.textPrimary
                                    }
                                    Text {
                                        anchors.right: parent.right
                                        anchors.rightMargin: 14
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: modelData.ratio.toFixed(1) + ":1  " + (modelData.pass ? "✓" : "!")
                                        font: theme.bodyStrongFont
                                        color: modelData.pass ? editorRoot.pal.success : editorRoot.pal.warning
                                    }
                                }
                            }
                        }
                    }

                    // Sharing
                    SectionTitle { text: qsTr("Share").toUpperCase() }
                    Rectangle {
                        Layout.fillWidth: true
                        radius: theme.radiusLg
                        color: editorRoot.pal.content
                        border.width: 1
                        border.color: editorRoot.pal.border
                        implicitHeight: 52
                        PlainInput {
                            objectName: "modernThemeName"
                            anchors.fill: parent
                            anchors.leftMargin: 14
                            anchors.rightMargin: 14
                            pal: editorRoot.pal
                            text: themeEditor.themeName
                            placeholderText: qsTr("Theme name")
                            maximumLength: 64
                            Accessible.name: qsTr("Theme name")
                            onTextEdited: themeEditor.themeName = text
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        TextButton { text: qsTr("Import…"); pal: editorRoot.pal; onClicked: themeEditor.importTheme() }
                        TextButton { text: qsTr("Export…"); pal: editorRoot.pal; onClicked: themeEditor.exportTheme() }
                        Item { Layout.fillWidth: true }
                    }
                    Text {
                        Layout.fillWidth: true
                        visible: themeEditor.message.length > 0
                        text: themeEditor.message
                        font: theme.captionFont
                        color: editorRoot.pal.success
                        wrapMode: Text.WordWrap
                    }
                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Theme files only contain colors and layout settings. They never contain database data.")
                        font: theme.captionFont
                        color: editorRoot.pal.textTertiary
                        wrapMode: Text.WordWrap
                    }
                }
            }

            // Footer
            Rectangle {
                id: footer
                anchors.bottom: parent.bottom
                width: parent.width
                height: 60
                color: editorRoot.pal.sidebar
                Rectangle { width: parent.width; height: 1; color: editorRoot.pal.border }
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 20
                    anchors.rightMargin: 20
                    spacing: 8
                    AbstractButton {
                        id: resetButton
                        text: qsTr("Reset")
                        hoverEnabled: true
                        Accessible.name: qsTr("Reset to defaults")
                        onClicked: themeEditor.resetToDefaults()
                        background: Item {}
                        contentItem: Text { text: resetButton.text; font: theme.bodyFont; color: editorRoot.pal.accent; opacity: resetButton.hovered ? 1 : 0.8 }
                    }
                    AbstractButton {
                        id: advancedButton
                        text: qsTr("Style sheet…")
                        hoverEnabled: true
                        Accessible.name: qsTr("Advanced: custom style sheet")
                        onClicked: themeEditor.openAdvanced()
                        background: Item {}
                        contentItem: Text { text: advancedButton.text; font: theme.bodyFont; color: editorRoot.pal.accent; opacity: advancedButton.hovered ? 1 : 0.8 }
                    }
                    Item { Layout.fillWidth: true }
                    TextButton {
                        objectName: "modernThemeDone"
                        text: qsTr("Done")
                        primary: true
                        pal: editorRoot.pal
                        onClicked: themeEditor.close()
                    }
                }
            }
        }
        Rectangle { Layout.fillHeight: true; implicitWidth: 1; color: editorRoot.pal.border }

        // ---------------- Live preview (synthetic data)
        ThemePreview {
            Layout.fillWidth: true
            Layout.fillHeight: true
        }
    }
}
