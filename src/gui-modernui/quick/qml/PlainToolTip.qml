// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer. Presentation only; see QuickBridge for the contract.

import QtQuick
import QtQuick.Controls.Basic

// Tooltip that shows its text as plain text. The tooltip of the Basic style (and so the attached ToolTip
// property) draws with a Text left at AutoText: a name from the database that looks like markup (an
// attachment called "<img src=...>") would be laid out as rich text and its image fetched. Every tooltip
// whose text can come from a database goes through this one.
ToolTip {
    id: tip
    delay: 600
    contentItem: Text {
        textFormat: Text.PlainText
        text: tip.text
        font: tip.font
        wrapMode: Text.Wrap
        color: tip.palette.toolTipText
    }
}
