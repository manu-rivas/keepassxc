// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickContextMenu for the contract.

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Context menu built from QuickContextMenu items: [{id, text, shortcut, icon, enabled, checkable, checked,
// separator, items}]. Submenus are ModernMenus too. picked(id) is emitted for the chosen item.
Menu {
    id: menu
    property var pal: theme.main
    property string iconName
    property var created: []
    signal picked(int id)

    topPadding: 5
    bottomPadding: 5
    leftPadding: 5
    rightPadding: 5
    overlap: 6
    cascade: true
    width: Math.max(220, Math.min(380, contentWidthHint + 10))
    property real contentWidthHint: 0

    // scenePos: the click in scene coordinates. The cursor position can't be used: under QQuickWidget the
    // offscreen window doesn't know where it is on screen, so popup() without a position opens elsewhere.
    function show(items, scenePos) {
        rebuild(items)
        if (scenePos && scenePos.x >= 0 && scenePos.y >= 0 && menu.parent) {
            const at = menu.parent.mapFromItem(null, scenePos.x, scenePos.y)
            popup(at.x, at.y)
        } else {
            popup()
        }
    }
    function rebuild(items) {
        for (const object of menu.created) {
            if (object instanceof Menu)
                menu.removeMenu(object)
            else
                menu.removeItem(object)
            // Created without a parent: nothing else frees them (their texts can name entry fields)
            object.destroy()
        }
        let widest = 0
        const created = []
        for (const entry of items) {
            if (entry.separator) {
                const separator = separatorComponent.createObject(null)
                menu.addItem(separator)
                created.push(separator)
                continue
            }
            widest = Math.max(widest, measure(entry))
            if (entry.items) {
                const sub = Qt.createComponent("ModernMenu.qml").createObject(null, {
                    title: entry.text, iconName: entry.icon, pal: menu.pal, enabled: entry.enabled
                })
                sub.rebuild(entry.items)
                sub.picked.connect(menu.picked)
                menu.addMenu(sub)
                created.push(sub)
            } else {
                const item = entryComponent.createObject(null, {
                    text: entry.text, iconName: entry.icon, shortcutText: entry.shortcut,
                    enabled: entry.enabled, checkable: entry.checkable, checked: entry.checked
                })
                const id = entry.id
                item.triggered.connect(() => menu.picked(id))
                menu.addItem(item)
                created.push(item)
            }
        }
        menu.created = created
        menu.contentWidthHint = widest
    }
    function measure(entry) {
        metrics.text = entry.text
        let width = 34 + metrics.advanceWidth + 24
        if (entry.shortcut && entry.shortcut.length > 0) {
            metrics.text = entry.shortcut
            width += metrics.advanceWidth + 16
        }
        if (entry.items)
            width += 16
        return width
    }

    TextMetrics { id: metrics; font: theme.bodyFont }

    background: Item {
        implicitWidth: 220
        // Soft shadow: two translucent layers under the card
        Rectangle {
            anchors.fill: parent
            anchors.margins: -1
            anchors.topMargin: 1
            anchors.bottomMargin: -4
            radius: theme.radiusLg + 3
            color: Qt.rgba(0, 0, 0, theme.dark ? 0.35 : 0.08)
        }
        Rectangle {
            anchors.fill: parent
            anchors.bottomMargin: -1
            radius: theme.radiusLg + 2
            color: Qt.rgba(0, 0, 0, theme.dark ? 0.25 : 0.06)
        }
        Rectangle {
            anchors.fill: parent
            radius: theme.radiusLg + 2
            color: menu.pal.surface
            border.width: 1
            border.color: menu.pal.border
        }
    }

    delegate: MenuEntry {
        // Items created by addMenu() for submenus
        iconName: subMenu && subMenu.iconName ? subMenu.iconName : ""
    }

    Component {
        id: entryComponent
        MenuEntry {}
    }
    Component {
        id: separatorComponent
        MenuSeparator {
            topPadding: 4
            bottomPadding: 4
            leftPadding: 10
            rightPadding: 10
            contentItem: Rectangle { implicitHeight: 1; color: menu.pal.border }
        }
    }

    component MenuEntry: MenuItem {
        id: entry
        property string iconName
        property string shortcutText
        // The menu this item is in (null while it is being destroyed)
        readonly property var pal: entry.menu && entry.menu.pal ? entry.menu.pal : theme.main
        implicitHeight: 30
        hoverEnabled: true
        Accessible.name: text
        background: Rectangle {
            radius: theme.radiusMd
            color: entry.enabled && (entry.highlighted || entry.hovered || entry.subMenu && entry.subMenu.opened)
                   ? entry.pal.surfaceHover : "transparent"
        }
        indicator: Item {}
        arrow: Item {}
        contentItem: RowLayout {
            spacing: 10
            Item {
                Layout.preferredWidth: 16
                Layout.preferredHeight: 16
                Layout.leftMargin: 6
                ModernIcon {
                    anchors.centerIn: parent
                    visible: !entry.checked && entry.iconName.length > 0
                    name: entry.iconName
                    size: 15
                    color: entry.enabled ? entry.pal.textSecondary : entry.pal.textTertiary
                }
                Text {
                    textFormat: Text.PlainText
                    anchors.centerIn: parent
                    visible: entry.checked
                    text: "✓"
                    font: theme.bodyStrongFont
                    color: entry.pal.accent
                }
            }
            Text {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                text: entry.text
                font: theme.bodyFont
                color: entry.enabled ? entry.pal.textPrimary : entry.pal.textTertiary
                elide: Text.ElideRight
            }
            Text {
                textFormat: Text.PlainText
                visible: entry.shortcutText.length > 0
                Layout.rightMargin: 8
                text: entry.shortcutText
                font: theme.captionFont
                color: entry.pal.textTertiary
            }
            Text {
                textFormat: Text.PlainText
                visible: !!entry.subMenu
                Layout.rightMargin: 8
                text: "›"
                font: theme.bodyStrongFont
                color: entry.pal.textTertiary
            }
        }
    }
}
