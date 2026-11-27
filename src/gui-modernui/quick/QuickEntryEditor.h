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

#ifndef KEEPASSXC_MODERNUI_QUICKENTRYEDITOR_H
#define KEEPASSXC_MODERNUI_QUICKENTRYEDITOR_H

#include <QDateTime>
#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QVariantList>

class DatabaseWidget;
class Entry;
class Group;
class QQuickItem;

namespace ModernUI
{
    /**
     * Editing session of one entry for the Qt Quick editor (bridge property "kpxc.editor").
     *
     * Non-secret initial values are properties. Secret values (the password and protected custom fields)
     * are never properties, return values or JavaScript values: fillPassword()/fillField() write them
     * straight into the QML text input that edits them, and save() reads them back from those inputs in
     * C++. They exist only inside the input item, as they do in a QLineEdit.
     *
     * Saving follows the Widgets Modern editor and EditEntryWidget::commitEntry(): beginUpdate()/endUpdate()
     * on an existing entry (history item), or a new Entry with a fresh UUID, the group's icon and
     * setGroup(). Custom attributes managed by other flows (TOTP settings, passkeys) are preserved.
     */
    class QuickEntryEditor : public QObject
    {
        Q_OBJECT
        Q_PROPERTY(bool creating READ creating CONSTANT)
        Q_PROPERTY(QString groupName READ groupName CONSTANT)
        Q_PROPERTY(QString title READ title CONSTANT)
        Q_PROPERTY(QString username READ username CONSTANT)
        Q_PROPERTY(QString url READ url CONSTANT)
        Q_PROPERTY(QString notes READ notes CONSTANT)
        Q_PROPERTY(QStringList tags READ tags CONSTANT)
        Q_PROPERTY(QStringList knownTags READ knownTags CONSTANT)
        Q_PROPERTY(bool expires READ expires CONSTANT)
        Q_PROPERTY(QString expiry READ expiry CONSTANT)
        // [{name, protected}] of the editable custom fields (values are loaded with fillField())
        Q_PROPERTY(QVariantList fields READ fields CONSTANT)
        Q_PROPERTY(int attachmentCount READ attachmentCount CONSTANT)
        Q_PROPERTY(bool hasTotp READ hasTotp CONSTANT)
        Q_PROPERTY(bool modified READ modified WRITE setModified NOTIFY modifiedChanged)
        Q_PROPERTY(QString error READ error NOTIFY errorChanged)

    public:
        QuickEntryEditor(DatabaseWidget* dbWidget, Entry* entry, Group* parentGroup, QObject* parent = nullptr);

        bool creating() const;
        Entry* entry() const;
        QString groupName() const;
        QString title() const;
        QString username() const;
        QString url() const;
        QString notes() const;
        QStringList tags() const;
        QStringList knownTags() const;
        bool expires() const;
        QString expiry() const;
        QVariantList fields() const;
        int attachmentCount() const;
        bool hasTotp() const;
        bool modified() const;
        void setModified(bool modified);
        QString error() const;

        // Writes the current password / the value of custom field `index` into a QML text input
        Q_INVOKABLE void fillPassword(QQuickItem* input) const;
        Q_INVOKABLE void fillField(int index, QQuickItem* input) const;
        // Opens the existing password generator; the applied password goes straight into `input`
        Q_INVOKABLE void generatePassword(QQuickItem* input);
        // Quality of the password in `input` (PasswordHealth::Quality as int), or -1 when empty
        Q_INVOKABLE int passwordQuality(QQuickItem* input) const;
        /**
         * Validates and saves. `form`: title, username, url, notes (strings), tags (string list), expires
         * (bool), expiry ("yyyy-MM-dd"), password (the password input item), fields ([{name, protected,
         * input}]).
         */
        Q_INVOKABLE bool save(const QVariantMap& form);
        // Asks to discard when modified; ends the session
        Q_INVOKABLE void cancel();
        // Saves (when modified or new), then asks for the standard editor for the remaining options
        Q_INVOKABLE void moreOptions(const QVariantMap& form);

    signals:
        void finished(Entry* savedEntry);
        void moreOptionsRequested(Entry* entry);
        void passwordGenerated();
        void modifiedChanged();
        void errorChanged();

    private:
        void setError(const QString& error);

        QPointer<DatabaseWidget> m_dbWidget;
        QPointer<Entry> m_entry;
        QPointer<Group> m_parent;
        bool m_create;
        bool m_modified = false;
        QString m_error;
        QStringList m_preservedKeys;
        QStringList m_fieldKeys;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_QUICKENTRYEDITOR_H
