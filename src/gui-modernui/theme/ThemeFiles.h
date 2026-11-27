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

#ifndef KEEPASSXC_MODERNUI_THEMEFILES_H
#define KEEPASSXC_MODERNUI_THEMEFILES_H

#include <QString>

class QWidget;

namespace ModernUI
{
    /**
     * Import and export of Modern UI theme files (".kpxctheme", see Appearance::toThemeFile()).
     * Local files only. Importing applies and saves the theme's appearance.
     */
    namespace ThemeFiles
    {
        QString fileFilter();

        bool importFromPath(const QString& path, QString* name = nullptr, QString* error = nullptr);
        bool exportToPath(const QString& path, const QString& name, QString* error = nullptr);

        // With file dialogs and error messages
        bool importWithDialog(QWidget* parent, QString* name = nullptr);
        bool exportWithDialog(QWidget* parent, const QString& name);
    } // namespace ThemeFiles
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_THEMEFILES_H
