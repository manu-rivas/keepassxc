// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickBridge for the contract.

import QtQuick

// Soft fade at the top and bottom edge of a scrolling area while there is more content in that direction,
// so a list cut by its viewport reads as "continues" instead of as a clipped row. Purely visual: it takes
// no input. Declare it inside the Flickable (ListView, TreeView...) it belongs to.
Item {
    id: fade
    required property Flickable flickable
    // The surface behind the list
    property color color: "white"
    property int size: 20

    parent: flickable
    anchors.fill: parent
    z: 50

    Rectangle {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: fade.size
        opacity: fade.flickable.atYBeginning ? 0 : 1
        Behavior on opacity { NumberAnimation { duration: 140 } }
        gradient: Gradient {
            GradientStop { position: 0; color: fade.color }
            GradientStop { position: 1; color: Qt.rgba(fade.color.r, fade.color.g, fade.color.b, 0) }
        }
    }
    Rectangle {
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        height: fade.size
        opacity: fade.flickable.atYEnd ? 0 : 1
        Behavior on opacity { NumberAnimation { duration: 140 } }
        gradient: Gradient {
            GradientStop { position: 0; color: Qt.rgba(fade.color.r, fade.color.g, fade.color.b, 0) }
            GradientStop { position: 1; color: fade.color }
        }
    }
}
