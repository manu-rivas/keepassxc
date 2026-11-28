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

#include "QuickIconLibrary.h"
#include "QuickSession.h"

#include <QFileInfo>
#include <QImage>

#include "core/Clock.h"
#include "core/Database.h"
#include "core/Metadata.h"
#include "core/Tools.h"
#include "gui-modernui/quick/QuickMessageBox.h"
#include "gui/DatabaseIcons.h"
#include "gui/DatabaseWidget.h"
#include "gui/FileDialog.h"
#include "gui/Icons.h"
#include "gui/MessageBox.h"

namespace ModernUI
{
    QuickIconLibrary::QuickIconLibrary(DatabaseWidget* dbWidget, int imageKey, QObject* parent)
        : QObject(parent)
        , m_dbWidget(dbWidget)
        , m_imageKey(imageKey)
    {
    }

    int QuickIconLibrary::builtinCount() const
    {
        return databaseIcons()->count();
    }

    QStringList QuickIconLibrary::customIcons() const
    {
        QStringList list;
        auto db = m_dbWidget ? m_dbWidget->database() : QSharedPointer<Database>();
        if (db) {
            for (const auto& uuid : db->metadata()->customIconsOrder()) {
                list << Tools::uuidToHex(uuid);
            }
        }
        return list;
    }

    QString QuickIconLibrary::builtinSource(int number) const
    {
        return QStringLiteral("image://modern/dbicon/%1").arg(number);
    }

    QString QuickIconLibrary::customSource(const QString& uuid) const
    {
        return QStringLiteral("image://modern/customicon/%1/%2").arg(m_imageKey).arg(uuid);
    }

    QString QuickIconLibrary::addFromFile()
    {
        // Closed while one of the dialogs below was open (lock, reload, another page): stop there
        SessionCall call(this);
        auto db = m_dbWidget ? m_dbWidget->database() : QSharedPointer<Database>();
        if (!db) {
            return {};
        }
        const auto filter =
            QStringLiteral("%1 (%2);;%3 (*)").arg(tr("Images"), Icons::imageFormatsFilter(), tr("All files"));
        const auto fileNames =
            fileDialog()->getOpenFileNames(m_dbWidget, tr("Select Image(s)"), FileDialog::getLastDir("icons"), filter);
        if (call.abandoned()) {
            return {};
        }
        if (fileNames.isEmpty()) {
            return {};
        }
        FileDialog::saveLastDir("icons", fileNames.first());

        QString selected;
        QStringList failed;
        for (const auto& fileName : fileNames) {
            QImage image(fileName);
            if (image.isNull()) {
                failed << QFileInfo(fileName).fileName();
                continue;
            }
            if (image.width() > 128 || image.height() > 128) {
                image = image.scaled(128, 128);
            }
            const auto bytes = Icons::saveToBytes(image);
            auto uuid = db->metadata()->findCustomIcon(bytes);
            if (uuid.isNull()) {
                uuid = QUuid::createUuid();
                db->metadata()->addCustomIcon(uuid, bytes, QFileInfo(fileName).baseName(), Clock::currentDateTimeUtc());
            }
            selected = Tools::uuidToHex(uuid);
        }
        if (!failed.isEmpty()) {
            QuickMessageBox::warning(m_dbWidget,
                                     tr("Some images could not be loaded"),
                                     tr("The following image(s) could not be loaded:", "", failed.size())
                                         + QStringLiteral("\n") + failed.mid(0, 8).join(QStringLiteral("\n")));
            if (call.abandoned()) {
                return {};
            }
        }
        emit customIconsChanged();
        return selected;
    }
} // namespace ModernUI
