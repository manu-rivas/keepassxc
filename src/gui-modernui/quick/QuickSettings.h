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

#include <QHash>
#include <QObject>
#include <QVariantList>
#include <QVariantMap>
#include <functional>

#include "keeshare/KeeShareSettings.h"

class QAction;

namespace ModernUI
{
    /**
     * Application settings for the Qt Quick renderer (presentation only).
     *
     * Every page of the standard settings: General, Security, Browser Integration, SSH Agent, KeeShare and
     * Shortcuts. Values are read and written through the same Config keys and objects (BrowserSettings,
     * SSHAgent, KeeShare, ActionCollection) with the same rules as ApplicationSettingsWidget and its pages:
     * inverted keys, settings managed by the organization (shown, not editable, never written),
     * minimize-after-unlock versus lock-on-minimize, removal of remembered files when remembering is turned off,
     * restart prompts for the language and the interface style.
     *
     * pages: [{id, title, icon}]
     * sections: [{page, title, icon, items: [item]}], item: {id, label, type, value, managed, enabled, ...}
     *   type "bool" | "choice" (options: [{value, label}]) | "number" (from, to, suffix) | "text" (placeholder,
     *   browse: "backup" | "proxy" | "browserFolder") | "shortcut" (value: {key, modifiers, text}) | "readonly"
     *   | "info" (level, rich) | "proxyMessage" | "button" (action) | "certificate"; bools may carry
     *   number: {id, value, from, to, suffix, managed}; enabledBy / disabledBy: id of a bool that enables /
     *   disables the item; whenOn / whenOff: {id: value} set when the bool is turned on / off (as the
     *   standard page's toggled() slots); "proxyMessage" is filled by the page from proxyMessage().
     * shortcuts: [{index, name, shortcut (portable text)}]
     * save() takes {id: value}; ids it does not know are ignored, ids that are not given are left alone.
     * The KeeShare key pair stays here: QML only sees the signer and the certificate fingerprint.
     */
    class QuickSettings : public QObject
    {
        Q_OBJECT
        Q_PROPERTY(QVariantList pages READ pages NOTIFY sectionsChanged)
        Q_PROPERTY(QVariantList sections READ sections NOTIFY sectionsChanged)
        Q_PROPERTY(QVariantList shortcuts READ shortcuts NOTIFY sectionsChanged)

    public:
        explicit QuickSettings(QObject* parent = nullptr);

        QVariantList pages() const;
        QVariantList sections() const;
        QVariantList shortcuts() const;

        Q_INVOKABLE bool save(const QVariantMap& values);
        Q_INVOKABLE void openStandard();

        // File and folder pickers for the "text" items with browse; returns the new text or ""
        Q_INVOKABLE QString browse(const QString& kind, const QString& current);
        Q_INVOKABLE bool resetSettings();
        Q_INVOKABLE bool importSettings();
        Q_INVOKABLE void exportSettings();
        // New KeeShare key pair (kept here until saved); returns {signer, fingerprint}
        Q_INVOKABLE QVariantMap generateCertificate();
        // Error shown on the browser page for the given values ("" when fine), as validateProxyLocation()
        Q_INVOKABLE QString proxyMessage(bool enabled, bool custom, const QString& location) const;

        // Shortcut capture, as ShortcutWidget (a key with at least one modifier): {key, modifiers, text,
        // portable}, or {} when it is not a shortcut
        Q_INVOKABLE QVariantMap keySequence(int key, int modifiers) const;
        Q_INVOKABLE QString nativeShortcut(const QString& portable) const;
        Q_INVOKABLE QString defaultShortcut(int index) const;
        // Action whose shortcut would be taken, considering the pending changes {index: portable}
        // (ShortcutSettingsWidget::onDoubleClicked); returns {index, name} or {} when there is no conflict
        Q_INVOKABLE QVariantMap shortcutConflict(int index, const QString& portable, const QVariantMap& changes) const;
        // Asks whether to take the shortcut from the conflicting action
        Q_INVOKABLE bool confirmShortcutConflict(const QString& name, const QString& portable);

    signals:
        void sectionsChanged();
        // The page should close (saved, or the standard settings took over)
        void finished();
        // Shown on the page (import errors, shortcut registration errors)
        void message(const QString& text);

    private:
        struct Setting
        {
            std::function<QVariant()> get;
            std::function<void(const QVariant&)> set;
            bool managed = false;
        };

        void reload();
        void buildRegistry();
        void buildSections();
        QVariantMap item(const QString& id,
                         const QString& type,
                         const QString& label,
                         const QVariantMap& extra = {}) const;
        QVariantMap numberInfo(const QString& id, int from, int to, const QString& suffix) const;
        QAction* actionAt(int index) const;

        QHash<QString, Setting> m_registry;
        QVariantList m_sections;
        KeeShareSettings::Own m_own;
        bool m_ownChanged = false;
        QString m_sshStatus;
        QString m_sshStatusLevel;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_QUICKSETTINGS_H
