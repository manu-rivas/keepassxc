/*
 *  Copyright (C) 2026 KeePassXC Team <team@keepassxc.org>
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 2 or (at your option)
 *  version 3 of the License.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef KEEPASSXC_MODERNUI_QUICKICONLIBRARY_H
#define KEEPASSXC_MODERNUI_QUICKICONLIBRARY_H

#include <QObject>
#include <QPointer>
#include <QStringList>

class DatabaseWidget;

namespace ModernUI
{
    /**
     * Icons an entry or group can use, for the Qt Quick icon picker: the built-in database icons and the
     * database's custom icons. Images are served by QuickImageProvider ("dbicon/<n>",
     * "customicon/<view key>/<uuid>"). Adding an image follows EditWidgetIcons::addCustomIconFromFile():
     * scaled to at most 128x128, deduplicated, stored in the database metadata immediately (as upstream does,
     * outside the entry/group transaction). Downloading favicons is not offered (the build is offline).
     */
    class QuickIconLibrary : public QObject
    {
        Q_OBJECT
        Q_PROPERTY(int builtinCount READ builtinCount CONSTANT)
        Q_PROPERTY(QStringList customIcons READ customIcons NOTIFY customIconsChanged)

    public:
        QuickIconLibrary(DatabaseWidget* dbWidget, int imageKey, QObject* parent = nullptr);

        int builtinCount() const;
        QStringList customIcons() const;

        Q_INVOKABLE QString builtinSource(int number) const;
        Q_INVOKABLE QString customSource(const QString& uuid) const;
        // Opens a file dialog; returns the uuid (hex) of the last image added or found, or an empty string
        Q_INVOKABLE QString addFromFile();

    signals:
        void customIconsChanged();

    private:
        QPointer<DatabaseWidget> m_dbWidget;
        int m_imageKey;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_QUICKICONLIBRARY_H
