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

#include "ThemeFiles.h"

#include <QFile>
#include <QFileInfo>
#include <QObject>
#include <QSaveFile>

#include "gui-modernui/quick/QuickMessageBox.h"
#include "gui-modernui/theme/Appearance.h"
#include "gui/FileDialog.h"
#include "gui/MessageBox.h"

namespace ModernUI::ThemeFiles
{
    QString fileFilter()
    {
        return QObject::tr("KeePassXC themes (*.kpxctheme);;JSON files (*.json)");
    }

    bool importFromPath(const QString& path, QString* name, QString* error)
    {
        const QFileInfo info(path);
        if (!info.isFile() || info.size() > Appearance::MaxThemeFileSize) {
            if (error) {
                *error = info.isFile() ? QObject::tr("The theme file is too large.")
                                       : QObject::tr("The theme file could not be found.");
            }
            return false;
        }
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            if (error) {
                *error = file.errorString();
            }
            return false;
        }
        const auto appearance = Appearance::fromThemeFile(file.read(Appearance::MaxThemeFileSize + 1), name, error);
        if (!appearance) {
            return false;
        }
        appearance->save();
        return true;
    }

    bool exportToPath(const QString& path, const QString& name, QString* error)
    {
        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly) || file.write(Appearance::current().toThemeFile(name)) < 0
            || !file.commit()) {
            if (error) {
                *error = file.errorString();
            }
            return false;
        }
        return true;
    }

    bool importWithDialog(QWidget* parent, QString* name)
    {
        const auto path = fileDialog()->getOpenFileName(parent, QObject::tr("Import Theme"), {}, fileFilter());
        if (path.isEmpty()) {
            return false;
        }
        QString error;
        if (!importFromPath(path, name, &error)) {
            QuickMessageBox::warning(parent, QObject::tr("Import Theme"), error);
            return false;
        }
        return true;
    }

    bool exportWithDialog(QWidget* parent, const QString& name)
    {
        auto fileName = name.trimmed().isEmpty() ? QObject::tr("My theme") : name.trimmed();
        fileName.replace(QLatin1Char('/'), QLatin1Char('-'));
        auto path = fileDialog()->getSaveFileName(
            parent, QObject::tr("Export Theme"), fileName + QStringLiteral(".kpxctheme"), fileFilter());
        if (path.isEmpty()) {
            return false;
        }
        QString error;
        if (!exportToPath(path, name, &error)) {
            QuickMessageBox::warning(parent, QObject::tr("Export Theme"), error);
            return false;
        }
        return true;
    }
} // namespace ModernUI::ThemeFiles
