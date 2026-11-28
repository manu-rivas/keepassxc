// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickBridge for the contract.

import QtQuick

// Tag chip in the style chosen in Appearance (theme.tagStyle: subtle | filled | outline). The tag's own color
// (kpxc.tagColors) wins; tags without one use the accent or a neutral gray (theme.tagTint). Text always keeps
// a readable contrast with the chip.
Rectangle {
    id: chip
    property string text
    property var pal: theme.details
    property bool removable: false
    property bool small: false
    signal removeClicked()

    // Own keys only: a tag may be named "constructor" or "toString"
    readonly property string ownColor: (Object.prototype.hasOwnProperty.call(kpxc.tagColors, chip.text) ? kpxc.tagColors[chip.text] : "")
    readonly property color base: ownColor.length > 0 ? ownColor
                                : theme.tagTint === "accent" ? pal.accent : pal.textSecondary
    readonly property string style: theme.tagStyle

    function luminance(c) {
        const lin = (v) => v <= 0.03928 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4)
        return 0.2126 * lin(c.r) + 0.7152 * lin(c.g) + 0.0722 * lin(c.b)
    }
    // The base color pushed toward the panel's text color until it reads on the panel
    function readable(c) {
        let color = Qt.tint(c, "transparent")
        for (let i = 0; i < 6; ++i) {
            const l1 = luminance(color)
            const l2 = luminance(Qt.tint(pal.background, "transparent"))
            const ratio = (Math.max(l1, l2) + 0.05) / (Math.min(l1, l2) + 0.05)
            if (ratio >= 4.5)
                break
            color = pal.dark ? Qt.lighter(color, 1.25) : Qt.darker(color, 1.25)
        }
        return color
    }
    readonly property color foreground: style === "filled" ? (luminance(base) > 0.4 ? "#1d1d1f" : "#ffffff")
                                                           : readable(base)

    radius: height / 2
    implicitHeight: small ? 22 : 26
    implicitWidth: chipRow.implicitWidth + (small ? 18 : 16)
    color: style === "filled" ? base
         : style === "outline" ? "transparent"
         : Qt.rgba(base.r, base.g, base.b, pal.dark ? 0.22 : 0.13)
    border.width: style === "outline" ? 1.5 : 0
    border.color: base
    Accessible.role: Accessible.StaticText
    Accessible.name: text

    Row {
        id: chipRow
        anchors.centerIn: parent
        spacing: 4
        Text {
            textFormat: Text.PlainText
            anchors.verticalCenter: parent.verticalCenter
            text: chip.text
            font: theme.captionFont
            color: chip.foreground
        }
        Text {
            textFormat: Text.PlainText
            visible: chip.removable
            anchors.verticalCenter: parent.verticalCenter
            text: "×"
            font.pixelSize: 14
            color: chip.foreground
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("Remove tag %1").arg(chip.text)
            TapHandler { onTapped: chip.removeClicked() }
        }
    }
}
