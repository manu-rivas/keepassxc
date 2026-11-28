// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer.

#ifndef KEEPASSXC_MODERNUI_QUICKDISPLAYTEXT_H
#define KEEPASSXC_MODERNUI_QUICKDISPLAYTEXT_H

#include <QString>

class Entry;

namespace ModernUI
{
    namespace DisplayText
    {
        // What stands in for a secret a placeholder would have produced
        QString mask();

        // Text of an entry field (title, username, URL, notes) as the scene may show it. Placeholders are
        // resolved as Entry::resolveMultiplePlaceholders() does, except the ones that yield a secret:
        // {PASSWORD}, {TOTP}, {URL:PASSWORD}, {URL:USERINFO}, protected {S:attributes} and {REF:P@...}
        // come out masked, at any depth of indirection (a title "{USERNAME}" whose username is
        // "{PASSWORD}", a reference to an entry whose title is "{PASSWORD}", a {T-CONV:} around one).
        // These fields are ordinary strings in the scene, outside SecretText and the "hide" settings.
        QString resolve(const Entry* entry, const QString& text);
    } // namespace DisplayText
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_QUICKDISPLAYTEXT_H
