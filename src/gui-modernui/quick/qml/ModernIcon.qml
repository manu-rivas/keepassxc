// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickBridge for the contract.

import QtQuick

// Modern UI icon tinted to a theme color (rendered by QuickImageProvider at the screen's pixel ratio)
Image {
    id: icon
    property string name
    property color color: "black"
    property int size: 16

    width: size
    height: size
    visible: name.length > 0
    source: name.length > 0 ? "image://modern/icon/" + name + "/" + String(color).substring(1) : ""
    sourceSize: Qt.size(size * Screen.devicePixelRatio, size * Screen.devicePixelRatio)
    fillMode: Image.PreserveAspectFit
    smooth: true
    asynchronous: false
    cache: true
}
