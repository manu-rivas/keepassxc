// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickBridge for the contract.

import QtQuick

// Countdown ring for the one-time password; drains clockwise and turns to the warning color at 5 s
Canvas {
    id: ring
    property int period: 30
    property var pal: theme.details
    property real now: Date.now()
    readonly property real remaining: period - ((now / 1000) % period)

    width: 16
    height: 16
    Accessible.role: Accessible.ProgressBar
    Accessible.name: qsTr("Time remaining for the one-time password")
    Accessible.description: qsTr("%n second(s)", "", Math.ceil(remaining))

    Timer {
        interval: 100
        running: ring.visible
        repeat: true
        onTriggered: ring.now = Date.now()
    }
    onNowChanged: requestPaint()
    onPalChanged: requestPaint()

    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        const r = width / 2 - 1.5
        ctx.lineWidth = 2
        ctx.strokeStyle = pal.border
        ctx.beginPath()
        ctx.arc(width / 2, height / 2, r, 0, 2 * Math.PI)
        ctx.stroke()
        ctx.strokeStyle = remaining <= 5 ? pal.warning : pal.accent
        ctx.lineCap = "round"
        ctx.beginPath()
        const start = -Math.PI / 2
        ctx.arc(width / 2, height / 2, r, start, start + 2 * Math.PI * (remaining / period), false)
        ctx.stroke()
    }
}
