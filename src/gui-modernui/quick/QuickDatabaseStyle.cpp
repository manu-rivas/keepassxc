// Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only
// Modern UI (fork addition): Qt Quick renderer.

#include "QuickDatabaseStyle.h"

#include "core/CustomData.h"
#include "core/Database.h"
#include "core/Metadata.h"

namespace ModernUI
{
    namespace
    {
        const QString ThemeKey = QStringLiteral("KPXC_MODERNUI_STYLE");
        const QString ModeKey = QStringLiteral("KPXC_MODERNUI_STYLE_MODE");

        QString validMode(const QString& mode)
        {
            return mode == QLatin1String("light") || mode == QLatin1String("dark") ? mode : QStringLiteral("auto");
        }
    } // namespace

    bool DatabaseStyle::isSet() const
    {
        return appearance.has_value() || mode != QLatin1String("auto");
    }

    DatabaseStyle DatabaseStyle::read(const QSharedPointer<Database>& db)
    {
        DatabaseStyle style;
        if (!db || !db->isInitialized()) {
            return style;
        }
        const auto data = db->metadata()->customData();
        if (data->contains(ModeKey)) {
            style.mode = validMode(data->value(ModeKey));
        }
        if (data->contains(ThemeKey)) {
            const auto text = data->value(ThemeKey).toUtf8();
            if (text.size() <= Appearance::MaxThemeFileSize) {
                style.appearance = Appearance::fromThemeFile(text);
            }
        }
        return style;
    }

    void DatabaseStyle::write(const QSharedPointer<Database>& db, const DatabaseStyle& style)
    {
        if (!db || !db->isInitialized()) {
            return;
        }
        auto data = db->metadata()->customData();
        const auto theme = style.appearance ? QString::fromUtf8(style.appearance->toThemeFile(QString())) : QString();
        if (theme.isEmpty()) {
            if (data->contains(ThemeKey)) {
                data->remove(ThemeKey);
            }
        } else if (data->value(ThemeKey) != theme) {
            data->set(ThemeKey, theme);
        }
        const auto mode = validMode(style.mode);
        if (mode == QLatin1String("auto")) {
            if (data->contains(ModeKey)) {
                data->remove(ModeKey);
            }
        } else if (data->value(ModeKey) != mode) {
            data->set(ModeKey, mode);
        }
    }
} // namespace ModernUI
