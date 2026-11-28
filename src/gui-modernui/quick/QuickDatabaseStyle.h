// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer.

#ifndef KEEPASSXC_MODERNUI_QUICKDATABASESTYLE_H
#define KEEPASSXC_MODERNUI_QUICKDATABASESTYLE_H

#include <QSharedPointer>
#include <QString>

#include <optional>

#include "gui-modernui/theme/Appearance.h"

class Database;

namespace ModernUI
{
    /**
     * The look of one database: its own appearance (accent, panel colors, density, corners, tags) and
     * whether it is shown light, dark or as the application is.
     *
     * Kept in the database's custom data, inside the encrypted file: it travels with the database and other
     * KeePass programs leave it alone. The appearance is stored as a theme file (Appearance::toThemeFile),
     * read back with the same strict parser as an imported theme: colors only, names from fixed lists, a
     * size limit. A database cannot hide text or warnings with it, Theme enforces contrast on any color.
     */
    struct DatabaseStyle
    {
        std::optional<Appearance> appearance;
        // "auto" (as the application), "light" or "dark"
        QString mode = QStringLiteral("auto");

        bool isSet() const;

        static DatabaseStyle read(const QSharedPointer<Database>& db);
        // An unset style removes the keys
        static void write(const QSharedPointer<Database>& db, const DatabaseStyle& style);
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_QUICKDATABASESTYLE_H
