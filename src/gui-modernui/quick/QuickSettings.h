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

#ifndef KEEPASSXC_MODERNUI_QUICKSETTINGS_H
#define KEEPASSXC_MODERNUI_QUICKSETTINGS_H

#include <QObject>
#include <QVariantList>
#include <QVariantMap>

namespace ModernUI
{
    /**
     * Application settings for the Qt Quick renderer (presentation only).
     *
     * The common General and Security settings, stored in the same Config keys and with the same rules as
     * ApplicationSettingsWidget: inverted keys, settings managed by the organization (shown, not editable,
     * never written), minimize-after-unlock versus lock-on-minimize, and the removal of remembered files when
     * remembering is turned off. Everything else (browser, SSH agent, KeeShare, language, toolbar...) stays
     * in the standard settings (openStandard()).
     *
     * sections: [{title, icon, items: [{id, label, type: "bool"|"choice", value, managed, enabled,
     *             options?: [{value, label}], number?: {id, value, from, to, suffix, managed}}]}]
     * save() takes {id: value} for the items and numbers.
     */
    class QuickSettings : public QObject
    {
        Q_OBJECT
        Q_PROPERTY(QVariantList sections READ sections NOTIFY sectionsChanged)

    public:
        explicit QuickSettings(QObject* parent = nullptr);

        QVariantList sections() const;

        Q_INVOKABLE bool save(const QVariantMap& values);
        Q_INVOKABLE void openStandard();

    signals:
        void sectionsChanged();
        // The page should close (saved, or the standard settings took over)
        void finished();
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_QUICKSETTINGS_H
