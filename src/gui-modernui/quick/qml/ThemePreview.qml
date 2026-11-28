// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickBridge for the contract.

import QtQuick
import QtQuick.Layouts

// Mock-up of the application drawn from the theme tokens, with synthetic sample entries only (never data of
// a database). scene: "main" (the three panes) or "editor" (an entry being edited).
// With interactive set, every part answers to the pointer: hovering names it and a click emits
// picked(target), where target is the setting that styles it: "area:<id>" (topbar, sidebar, list, details,
// cards), "accent", "layout", "tags" or "theme".
Rectangle {
    id: preview
    objectName: "modernThemePreview"
    property string scene: "main"
    property bool interactive: false
    // The small caption of the embedded preview; the studio has its own header
    property bool captioned: true
    signal picked(string target)
    color: theme.main.sidebar

    readonly property var sample: [
        { title: "Email", user: "alex@example.com", hue: 0.58 },
        { title: "Demo Bank", user: "customer-0042", hue: 0.42 },
        { title: "Forum", user: "alex_d", hue: 0.62 },
        { title: "Photo Share", user: "alex.demo", hue: 0.70 },
        { title: "Streaming", user: "alex@example.com", hue: 0.02 },
        { title: "Wi-Fi Home", user: "admin", hue: 0.12 }
    ]

    // A part of the mock-up that can be clicked. Declared before the content it backs (so the content's own
    // zones sit above it), or last inside a small element to cover it.
    component Zone: MouseArea {
        id: zone
        property string target
        property string label
        property real outlineRadius: theme.radiusMd
        anchors.fill: parent
        enabled: preview.interactive
        visible: preview.interactive
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        Accessible.role: Accessible.Button
        Accessible.name: qsTr("Edit: %1").arg(label)
        onClicked: preview.picked(target)
        Rectangle {
            anchors.fill: parent
            anchors.margins: 1
            visible: zone.containsMouse
            radius: zone.outlineRadius
            color: "transparent"
            border.width: 2
            border.color: theme.main.focusRing
        }
        // What a click edits
        Rectangle {
            visible: zone.containsMouse
            x: Math.max(4, Math.min(zone.mouseX + 12, zone.width - width - 4))
            y: Math.max(4, Math.min(zone.mouseY + 16, zone.height - height - 4))
            width: zoneLabel.implicitWidth + 14
            height: zoneLabel.implicitHeight + 8
            radius: 6
            color: theme.main.textPrimary
            z: 10
            Text {
                id: zoneLabel
                textFormat: Text.PlainText
                anchors.centerIn: parent
                text: zone.label
                font: theme.captionFont
                color: theme.main.background
            }
        }
    }

    // A tag as TagChip draws it (which needs a database for the tags' own colors)
    component MockTag: Rectangle {
        id: tag
        property string text
        property var pal: theme.sidebar
        readonly property color base: theme.tagTint === "accent" ? pal.accent : pal.textSecondary
        function luminance(c) { return 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b }
        radius: height / 2
        implicitHeight: 22
        implicitWidth: tagText.implicitWidth + 18
        color: theme.tagStyle === "filled" ? base
             : theme.tagStyle === "outline" ? "transparent"
             : Qt.rgba(base.r, base.g, base.b, pal.dark ? 0.22 : 0.13)
        border.width: theme.tagStyle === "outline" ? 1.5 : 0
        border.color: base
        Text {
            id: tagText
            textFormat: Text.PlainText
            anchors.centerIn: parent
            text: tag.text
            font: theme.captionFont
            color: theme.tagStyle === "filled" ? (tag.luminance(tag.base) > 0.55 ? "#1d1d1f" : "#ffffff") : tag.base
        }
        Zone { target: "tags"; label: qsTr("Tags"); outlineRadius: tag.radius }
    }

    component Avatar: Rectangle {
        id: avatar
        property string letter
        property real hue
        property var pal: theme.list
        property int size: theme.avatarSize - 6
        width: size
        height: size
        radius: theme.radiusMd
        color: Qt.hsla(hue, 0.45, pal.dark ? 0.28 : 0.90, 1)
        Text {
            textFormat: Text.PlainText
            anchors.centerIn: parent
            text: avatar.letter
            font: theme.bodyStrongFont
            color: Qt.hsla(avatar.hue, 0.55, avatar.pal.dark ? 0.80 : 0.32, 1)
        }
        Zone { target: "layout"; label: qsTr("Avatars, density and corners") }
    }

    Text {
        textFormat: Text.PlainText
        visible: preview.captioned
        x: 24
        y: 18
        text: qsTr("Preview")
        font: theme.sectionFont
        color: theme.main.textTertiary
    }

    Rectangle {
        id: frame
        anchors.fill: parent
        anchors.margins: preview.captioned ? 24 : 0
        anchors.topMargin: preview.captioned ? 44 : 0
        radius: preview.captioned ? theme.radiusLg + 2 : theme.radiusSm
        clip: true
        color: theme.main.content
        border.width: 1
        border.color: theme.main.borderStrong

        // The outline again, above the panes that cover the frame's own
        Rectangle {
            anchors.fill: parent
            z: 20
            radius: frame.radius
            color: "transparent"
            border.width: 1
            border.color: theme.main.borderStrong
        }

        // ---- Tab strip of the open databases (both scenes), when they are set to be tabs
        Rectangle {
            id: mockBar
            visible: !preview.captioned && typeof chrome !== "undefined" && !!chrome && chrome.databaseTabs === true
            x: 1
            y: 1
            width: parent.width - 2
            height: visible ? 34 : 0
            color: theme.main.background
            Zone { target: "area:topbar"; label: qsTr("Tab strip color") }
            Row {
                x: 8
                anchors.verticalCenter: parent.verticalCenter
                spacing: 4
                Repeater {
                    model: ["Demo Vault", "Work"]
                    delegate: Rectangle {
                        required property string modelData
                        required property int index
                        width: tabText.implicitWidth + 34
                        height: 24
                        radius: theme.radiusMd
                        color: index === 0 ? Qt.rgba(theme.main.accent.r, theme.main.accent.g, theme.main.accent.b,
                                                     theme.dark ? 0.22 : 0.12) : "transparent"
                        Rectangle {
                            x: 9
                            anchors.verticalCenter: parent.verticalCenter
                            width: 8
                            height: 8
                            radius: 4
                            color: index === 0 ? theme.main.accent : theme.main.textTertiary
                        }
                        Text {
                            id: tabText
                            textFormat: Text.PlainText
                            x: 24
                            anchors.verticalCenter: parent.verticalCenter
                            text: modelData
                            font: theme.captionFont
                            color: index === 0 ? theme.main.textPrimary : theme.main.textSecondary
                        }
                    }
                }
            }
            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: theme.main.border }
        }

        // ---- Main window: sidebar, list, details
        RowLayout {
            visible: preview.scene !== "editor"
            anchors.fill: parent
            anchors.margins: 1
            anchors.topMargin: 1 + mockBar.height
            spacing: 0

            // Sidebar
            Rectangle {
                Layout.fillHeight: true
                Layout.preferredWidth: Math.max(130, frame.width * 0.22)
                color: theme.sidebar.background
                clip: true
                Zone { target: "area:sidebar"; label: qsTr("Sidebar color") }
                Column {
                    x: 10
                    y: 14
                    width: parent.width - 20
                    spacing: 3
                    // The database menu
                    Item {
                        width: parent.width
                        height: 34
                        Rectangle {
                            x: 4
                            width: 22
                            height: 22
                            radius: theme.radiusMd
                            color: theme.sidebar.accent
                            ModernIcon { anchors.centerIn: parent; name: "database"; size: 13; color: theme.sidebar.textOnAccent }
                            Zone { target: "accent"; label: qsTr("Accent color") }
                        }
                        Text {
                            textFormat: Text.PlainText
                            x: 34
                            y: 3
                            text: "Demo Vault"
                            font: theme.bodyStrongFont
                            color: theme.sidebar.textPrimary
                        }
                    }
                    Repeater {
                        model: [qsTr("All Entries"), "Work", "Social", "Finance"]
                        delegate: Rectangle {
                            required property string modelData
                            required property int index
                            width: parent.width
                            height: theme.sidebarRowHeight - 4
                            radius: theme.radiusMd
                            color: index === 0 ? theme.sidebar.surfaceSelected : "transparent"
                            Text {
                                textFormat: Text.PlainText
                                x: 10
                                anchors.verticalCenter: parent.verticalCenter
                                text: modelData
                                font: index === 0 ? theme.bodyStrongFont : theme.bodyFont
                                color: theme.sidebar.textPrimary
                            }
                            Zone {
                                target: index === 0 ? "accent" : "layout"
                                label: index === 0 ? qsTr("Selection (accent color)") : qsTr("Row height (density)")
                            }
                        }
                    }
                    Text {
                        textFormat: Text.PlainText
                        visible: !preview.captioned
                        text: qsTr("Tags")
                        font: theme.captionFont
                        color: theme.sidebar.textTertiary
                        leftPadding: 6
                        topPadding: 12
                        bottomPadding: 4
                    }
                    Flow {
                        visible: !preview.captioned
                        x: 4
                        width: parent.width - 8
                        spacing: 6
                        Repeater {
                            model: ["work", "2fa", "shared"]
                            MockTag { required property string modelData; text: modelData }
                        }
                    }
                }
            }
            Rectangle { Layout.fillHeight: true; implicitWidth: 1; color: theme.main.border }

            // List
            Rectangle {
                Layout.fillHeight: true
                Layout.preferredWidth: Math.max(170, frame.width * 0.30)
                color: theme.list.background
                clip: true
                Zone { target: "area:list"; label: qsTr("List color") }
                Column {
                    y: 12
                    width: parent.width
                    spacing: 2
                    // Search and New Entry
                    Item {
                        visible: !preview.captioned
                        width: parent.width
                        height: 34
                        Rectangle {
                            x: 10
                            width: parent.width - 48
                            height: 24
                            radius: theme.radiusMd
                            color: theme.list.surfaceHover
                            ModernIcon { x: 7; anchors.verticalCenter: parent.verticalCenter; name: "search"; size: 12; color: theme.list.textTertiary }
                            Text {
                                textFormat: Text.PlainText
                                x: 26
                                anchors.verticalCenter: parent.verticalCenter
                                text: qsTr("Search")
                                font: theme.captionFont
                                color: theme.list.textTertiary
                            }
                        }
                        ModernIcon { x: parent.width - 28; y: 5; name: "plus"; size: 14; color: theme.list.textSecondary }
                    }
                    Text { textFormat: Text.PlainText; x: 14; text: qsTr("All Entries"); font: theme.bodyStrongFont; color: theme.list.textPrimary; bottomPadding: 6 }
                    Repeater {
                        model: preview.captioned ? preview.sample.slice(0, 4) : preview.sample
                        delegate: Rectangle {
                            id: mockRow
                            required property var modelData
                            required property int index
                            x: 6
                            width: parent.width - 12
                            height: theme.entryRowHeight - 6
                            radius: theme.radiusMd
                            color: index === 1 ? theme.list.surfaceSelected : "transparent"
                            Zone {
                                target: mockRow.index === 1 ? "accent" : "layout"
                                label: mockRow.index === 1 ? qsTr("Selection (accent color)") : qsTr("Row height and second line")
                            }
                            Row {
                                x: 10
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: 10
                                Avatar { letter: mockRow.modelData.title[0]; hue: mockRow.modelData.hue }
                                Column {
                                    anchors.verticalCenter: parent.verticalCenter
                                    Text { textFormat: Text.PlainText; text: mockRow.modelData.title; font: theme.bodyStrongFont; color: theme.list.textPrimary }
                                    Text {
                                        textFormat: Text.PlainText
                                        visible: theme.showSecondaryLine
                                        text: mockRow.modelData.user
                                        font: theme.captionFont
                                        color: theme.list.textSecondary
                                    }
                                }
                            }
                        }
                    }
                }
            }
            Rectangle { Layout.fillHeight: true; implicitWidth: 1; color: theme.main.border }

            // Details
            Rectangle {
                Layout.fillHeight: true
                Layout.fillWidth: true
                color: theme.details.background
                clip: true
                Zone { target: "area:details"; label: qsTr("Details color") }
                Column {
                    x: 18
                    y: 18
                    width: parent.width - 36
                    spacing: 12
                    Row {
                        spacing: 10
                        Avatar { letter: "D"; hue: 0.42; pal: theme.details; size: 36 }
                        Text { textFormat: Text.PlainText; anchors.verticalCenter: parent.verticalCenter; text: "Demo Bank"; font: theme.headlineFont; color: theme.details.textPrimary }
                    }
                    Rectangle {
                        width: parent.width
                        height: 112
                        radius: theme.radiusLg
                        color: theme.details.surface
                        border.width: 1
                        border.color: theme.details.border
                        Zone { target: "area:cards"; label: qsTr("Card color"); outlineRadius: theme.radiusLg }
                        Column {
                            x: 14
                            y: 10
                            spacing: 10
                            Column {
                                Text { textFormat: Text.PlainText; text: qsTr("Username"); font: theme.captionFont; color: theme.details.cardTextSecondary }
                                Text { textFormat: Text.PlainText; text: "customer-0042"; font: theme.bodyFont; color: theme.details.cardText }
                            }
                            Column {
                                Text { textFormat: Text.PlainText; text: qsTr("Password"); font: theme.captionFont; color: theme.details.cardTextSecondary }
                                Text { textFormat: Text.PlainText; text: "••••••••••"; font: theme.bodyFont; color: theme.details.cardText }
                            }
                        }
                    }
                    Row {
                        spacing: 8
                        Rectangle {
                            width: saveText.implicitWidth + 24; height: 30; radius: theme.radiusMd
                            color: theme.details.accent
                            Text { textFormat: Text.PlainText; id: saveText; anchors.centerIn: parent; text: qsTr("Save"); font: theme.bodyStrongFont; color: theme.details.textOnAccent }
                            Zone { target: "accent"; label: qsTr("Accent color") }
                        }
                        Text {
                            textFormat: Text.PlainText
                            anchors.verticalCenter: parent.verticalCenter
                            width: parent.parent.width - saveText.implicitWidth - 32
                            elide: Text.ElideRight
                            text: "https://bank.example.com"
                            font: theme.bodyFont
                            color: theme.details.accent
                        }
                    }
                    Flow {
                        visible: !preview.captioned
                        width: parent.width
                        spacing: 6
                        Repeater {
                            model: ["finance", "2fa"]
                            MockTag { required property string modelData; text: modelData; pal: theme.details }
                        }
                    }
                    Rectangle {
                        width: parent.width
                        height: warn.implicitHeight + 14
                        radius: theme.radiusMd
                        color: theme.details.warningSurface
                        Text { textFormat: Text.PlainText; id: warn; x: 10; anchors.verticalCenter: parent.verticalCenter; text: qsTr("This entry expires soon."); font: theme.captionFont; color: theme.details.warning }
                        Zone { target: "theme"; label: qsTr("Notices follow the theme") }
                    }
                }
            }
        }

        // ---- An entry being edited
        Rectangle {
            visible: preview.scene === "editor"
            anchors.fill: parent
            anchors.margins: 1
            anchors.topMargin: 1 + mockBar.height
            color: theme.details.background
            clip: true
            Zone { target: "area:details"; label: qsTr("Details color") }
            Column {
                x: Math.max(18, (parent.width - width) / 2)
                y: 18
                width: Math.min(parent.width - 36, 520)
                spacing: 12
                Row {
                    spacing: 10
                    Avatar { letter: "D"; hue: 0.42; pal: theme.details; size: 36 }
                    Text { textFormat: Text.PlainText; anchors.verticalCenter: parent.verticalCenter; text: qsTr("Edit entry"); font: theme.headlineFont; color: theme.details.textPrimary }
                }
                Rectangle {
                    width: parent.width
                    height: fields.implicitHeight + 20
                    radius: theme.radiusLg
                    color: theme.details.surface
                    border.width: 1
                    border.color: theme.details.border
                    Zone { target: "area:cards"; label: qsTr("Card color"); outlineRadius: theme.radiusLg }
                    Column {
                        id: fields
                        x: 14
                        y: 10
                        width: parent.width - 28
                        spacing: 10
                        Repeater {
                            model: [{ label: qsTr("Title"), value: "Demo Bank", focused: true },
                                    { label: qsTr("Username"), value: "customer-0042", focused: false },
                                    { label: qsTr("Password"), value: "••••••••••••", focused: false }]
                            Column {
                                required property var modelData
                                width: parent.width
                                spacing: 1
                                Text {
                                    textFormat: Text.PlainText
                                    text: modelData.label
                                    font: theme.captionFont
                                    color: modelData.focused ? theme.details.accent : theme.details.cardTextSecondary
                                }
                                Text { textFormat: Text.PlainText; text: modelData.value; font: theme.bodyFont; color: theme.details.cardText }
                                Rectangle { width: parent.width; height: 1; color: modelData.focused ? theme.details.accent : theme.details.border }
                            }
                        }
                    }
                }
                Flow {
                    width: parent.width
                    spacing: 6
                    Repeater {
                        model: ["finance", "2fa", "shared"]
                        MockTag { required property string modelData; text: modelData; pal: theme.details }
                    }
                }
                Rectangle {
                    width: parent.width
                    height: errorText.implicitHeight + 14
                    radius: theme.radiusMd
                    color: theme.details.errorSurface
                    Text { id: errorText; textFormat: Text.PlainText; x: 10; anchors.verticalCenter: parent.verticalCenter; text: qsTr("The title is already in use in this group."); font: theme.captionFont; color: theme.details.error }
                    Zone { target: "theme"; label: qsTr("Notices follow the theme") }
                }
                Row {
                    spacing: 8
                    Rectangle {
                        width: cancelText.implicitWidth + 24; height: 30; radius: theme.radiusMd
                        color: theme.details.surface
                        border.width: 1
                        border.color: theme.details.border
                        Text { id: cancelText; textFormat: Text.PlainText; anchors.centerIn: parent; text: qsTr("Cancel"); font: theme.bodyStrongFont; color: theme.details.cardText }
                        Zone { target: "layout"; label: qsTr("Corners") }
                    }
                    Rectangle {
                        width: editorSave.implicitWidth + 24; height: 30; radius: theme.radiusMd
                        color: theme.details.accent
                        Text { id: editorSave; textFormat: Text.PlainText; anchors.centerIn: parent; text: qsTr("Save"); font: theme.bodyStrongFont; color: theme.details.textOnAccent }
                        Zone { target: "accent"; label: qsTr("Accent color") }
                    }
                }
            }
        }
    }
}
