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
#include <QScopedPointer>
#include <QStringList>
#include <QVariantList>

#include "QuickIconLibrary.h"

class DatabaseWidget;
class Entry;
class EntryAttachments;
class Group;
class QQuickItem;

namespace ModernUI
{
    /**
     * Editing session of one entry for the Qt Quick editor (bridge property "kpxc.editor").
     *
     * Non-secret values are properties. Secret values (the password and protected custom fields) are never
     * properties, return values or JavaScript values: fillPassword()/fillField() write them straight into the
     * QML text input that edits them, and save() reads them back from those inputs in C++. They exist only
     * inside the input item, as they do in a QLineEdit.
     *
     * Saving follows EditEntryWidget::commitEntry()/updateEntryData(): history deletions first, then
     * beginUpdate()/endUpdate() on an existing entry (one history item), or a new Entry with a fresh UUID, the
     * group's icon and setGroup(). Attachments are edited on a copy and committed with copyDataFrom(). Custom
     * attributes managed by other flows (TOTP settings, passkeys) are preserved. Restoring a history item
     * loads its values into the editor (as the standard editor does); nothing changes until Save.
     * SSH agent, colors, properties and passkey data stay in the standard editor ("Advanced").
     */
    class QuickEntryEditor : public QObject
    {
        Q_OBJECT
        Q_PROPERTY(bool creating READ creating CONSTANT)
        Q_PROPERTY(QString groupName READ groupName CONSTANT)
        Q_PROPERTY(QStringList knownTags READ knownTags CONSTANT)
        Q_PROPERTY(ModernUI::QuickIconLibrary* icons READ icons CONSTANT)
        Q_PROPERTY(bool browserAvailable READ browserAvailable CONSTANT)
        // Values of the entry, or of the history item being restored (re-read on loaded())
        Q_PROPERTY(QString title READ title NOTIFY loaded)
        Q_PROPERTY(QString username READ username NOTIFY loaded)
        Q_PROPERTY(QString url READ url NOTIFY loaded)
        Q_PROPERTY(QString notes READ notes NOTIFY loaded)
        Q_PROPERTY(QStringList tags READ tags NOTIFY loaded)
        Q_PROPERTY(bool expires READ expires NOTIFY loaded)
        Q_PROPERTY(QString expiry READ expiry NOTIFY loaded)
        // [{name, protected}] of the editable custom fields (values are loaded with fillField())
        Q_PROPERTY(QVariantList fields READ fields NOTIFY loaded)
        Q_PROPERTY(bool hasTotp READ hasTotp NOTIFY loaded)
        Q_PROPERTY(int iconNumber READ iconNumber NOTIFY loaded)
        Q_PROPERTY(QString iconUuid READ iconUuid NOTIFY loaded)
        Q_PROPERTY(bool autoTypeEnabled READ autoTypeEnabled NOTIFY loaded)
        Q_PROPERTY(bool customSequence READ customSequence NOTIFY loaded)
        Q_PROPERTY(QString sequence READ sequence NOTIFY loaded)
        // [{window, sequence}]
        Q_PROPERTY(QVariantList associations READ associations NOTIFY loaded)
        // [{key, label, checked, enabled}]; disabled options are set by the group
        Q_PROPERTY(QVariantList browserOptions READ browserOptions NOTIFY loaded)
        Q_PROPERTY(bool browserOverridden READ browserOverridden NOTIFY loaded)
        Q_PROPERTY(bool excludeFromReports READ excludeFromReports NOTIFY loaded)
        // [{name, size}] of the attachments being edited
        Q_PROPERTY(QVariantList attachments READ attachments NOTIFY attachmentsChanged)
        Q_PROPERTY(int attachmentCount READ attachmentCount NOTIFY attachmentsChanged)
        // [{index, time, title, username}], newest first, without items marked for deletion
        Q_PROPERTY(QVariantList history READ history NOTIFY historyChanged)
        Q_PROPERTY(QString restoredFrom READ restoredFrom NOTIFY loaded)
        Q_PROPERTY(bool modified READ modified WRITE setModified NOTIFY modifiedChanged)
        Q_PROPERTY(QString error READ error NOTIFY errorChanged)

    public:
        QuickEntryEditor(DatabaseWidget* dbWidget,
                         Entry* entry,
                         Group* parentGroup,
                         int imageKey = 0,
                         QObject* parent = nullptr);
        ~QuickEntryEditor() override;

        bool creating() const;
        Entry* entry() const;
        QString groupName() const;
        QStringList knownTags() const;
        QuickIconLibrary* icons() const;
        bool browserAvailable() const;
        QString title() const;
        QString username() const;
        QString url() const;
        QString notes() const;
        QStringList tags() const;
        bool expires() const;
        QString expiry() const;
        QVariantList fields() const;
        bool hasTotp() const;
        int iconNumber() const;
        QString iconUuid() const;
        bool autoTypeEnabled() const;
        bool customSequence() const;
        QString sequence() const;
        QVariantList associations() const;
        QVariantList browserOptions() const;
        bool browserOverridden() const;
        bool excludeFromReports() const;
        QVariantList attachments() const;
        int attachmentCount() const;
        QVariantList history() const;
        QString restoredFrom() const;
        bool modified() const;
        void setModified(bool modified);
        QString error() const;

        Q_INVOKABLE void fillPassword(QQuickItem* input) const;
        Q_INVOKABLE void fillField(int index, QQuickItem* input) const;
        Q_INVOKABLE void generatePassword(QQuickItem* input);
        Q_INVOKABLE int passwordQuality(QQuickItem* input) const;

        // Attachments (edited on a copy; committed on save)
        Q_INVOKABLE void addAttachments();
        Q_INVOKABLE void saveAttachment(const QString& name);
        Q_INVOKABLE void openAttachment(const QString& name);
        Q_INVOKABLE bool renameAttachment(const QString& name, const QString& newName);
        Q_INVOKABLE void removeAttachment(const QString& name);

        // History (applied on save)
        Q_INVOKABLE void restoreHistory(int index);
        Q_INVOKABLE void deleteHistory(int index);
        Q_INVOKABLE void deleteAllHistory();

        /**
         * Validates and commits the form. Keys: title, username, url, notes, tags, expires, expiry
         * ("yyyy-MM-dd"), password (the input item), fields ([{name, protected, input}]), iconNumber,
         * iconUuid, autoTypeEnabled, customSequence, sequence, associations ([{window, sequence}]),
         * browser ({option key: bool}), excludeFromReports. Returns false and sets error on invalid input.
         */
        Q_INVOKABLE bool save(const QVariantMap& form);
        Q_INVOKABLE void cancel();
        // Saves when needed, then asks for the standard editor (SSH agent, colors, properties)
        Q_INVOKABLE void moreOptions(const QVariantMap& form);

    signals:
        void finished(Entry* savedEntry);
        void moreOptionsRequested(Entry* entry);
        void passwordGenerated();
        void loaded();
        void attachmentsChanged();
        void historyChanged();
        void modifiedChanged();
        void errorChanged();

    private:
        void loadFrom(Entry* source);
        void setError(const QString& error);
        QList<Entry*> visibleHistory() const;

        QPointer<DatabaseWidget> m_dbWidget;
        QPointer<Entry> m_entry;
        QPointer<Group> m_parent;
        // The entry whose values are shown: m_entry, or a history item being restored
        QPointer<Entry> m_source;
        bool m_create;
        bool m_modified = false;
        QString m_error;
        QStringList m_preservedKeys;
        QStringList m_fieldKeys;
        QScopedPointer<EntryAttachments> m_attachments;
        QList<Entry*> m_deletedHistory;
        QuickIconLibrary* m_icons;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_QUICKENTRYEDITOR_H
