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

#ifndef KEEPASSXC_MODERNUI_QUICKBRIDGE_H
#define KEEPASSXC_MODERNUI_QUICKBRIDGE_H

#include <QAbstractItemModel>
#include <QItemSelectionModel>
#include <QObject>
#include <QPointer>
#include <QStringList>

class DatabaseWidget;
class Entry;
class EntryView;
class GroupView;
class TagView;

namespace ModernUI
{
    class QuickEntryModel;

    /**
     * The only interface between the QML view and KeePassXC (context property "kpxc").
     *
     * Exposes models and non-secret display data of the selected entry, and invokable *requests* that call
     * the existing DatabaseWidget slots and actions (copy, open URL, lock, edit...), so clipboard clearing,
     * confirmations, locking and auto-save behave exactly as in the Classic UI.
     *
     * Secrets (password, TOTP code) are never QML properties or invokable return values. They are read in
     * C++ by SecretText at paint time through secretValue(), which is not visible to QML.
     */
    class QuickBridge : public QObject
    {
        Q_OBJECT
        Q_PROPERTY(QAbstractItemModel* entryModel READ entryModel CONSTANT)
        Q_PROPERTY(QAbstractItemModel* groupModel READ groupModel CONSTANT)
        Q_PROPERTY(QItemSelectionModel* groupSelectionModel READ groupSelectionModel CONSTANT)
        Q_PROPERTY(QAbstractItemModel* tagModel READ tagModel CONSTANT)
        Q_PROPERTY(QString databaseName READ databaseName NOTIFY databaseChanged)
        Q_PROPERTY(QString listTitle READ listTitle NOTIFY listChanged)
        Q_PROPERTY(bool searchActive READ searchActive NOTIFY listChanged)
        Q_PROPERTY(bool allEntriesActive READ allEntriesActive NOTIFY listChanged)
        Q_PROPERTY(int currentRow READ currentRow NOTIFY currentChanged)
        Q_PROPERTY(bool hasEntry READ hasEntry NOTIFY currentChanged)
        Q_PROPERTY(QString entryTitle READ entryTitle NOTIFY currentChanged)
        Q_PROPERTY(QString entryAvatar READ entryAvatar NOTIFY currentChanged)
        Q_PROPERTY(QString entryGroup READ entryGroup NOTIFY currentChanged)
        Q_PROPERTY(QString entryUsername READ entryUsername NOTIFY currentChanged)
        Q_PROPERTY(QString entryUrl READ entryUrl NOTIFY currentChanged)
        Q_PROPERTY(QString entryNotes READ entryNotes NOTIFY currentChanged)
        Q_PROPERTY(QStringList entryTags READ entryTags NOTIFY currentChanged)
        Q_PROPERTY(QString entryExpiry READ entryExpiry NOTIFY currentChanged)
        Q_PROPERTY(bool entryExpired READ entryExpired NOTIFY currentChanged)
        Q_PROPERTY(QString entryModified READ entryModified NOTIFY currentChanged)
        Q_PROPERTY(int entryAttachmentCount READ entryAttachmentCount NOTIFY currentChanged)
        Q_PROPERTY(bool entryHasPassword READ entryHasPassword NOTIFY currentChanged)
        Q_PROPERTY(bool entryHasTotp READ entryHasTotp NOTIFY currentChanged)
        Q_PROPERTY(int totpPeriod READ totpPeriod NOTIFY currentChanged)
        Q_PROPERTY(bool passwordRevealAllowed READ passwordRevealAllowed NOTIFY currentChanged)
        Q_PROPERTY(bool totpVisible READ totpVisible NOTIFY currentChanged)

    public:
        enum class Secret
        {
            Password,
            Totp
        };

        QuickBridge(DatabaseWidget* dbWidget,
                    GroupView* groupView,
                    TagView* tagView,
                    EntryView* entryView,
                    QObject* parent = nullptr);

        QAbstractItemModel* entryModel() const;
        QAbstractItemModel* groupModel() const;
        QItemSelectionModel* groupSelectionModel() const;
        QAbstractItemModel* tagModel() const;
        QString databaseName() const;
        QString listTitle() const;
        bool searchActive() const;
        bool allEntriesActive() const;
        int currentRow() const;
        bool hasEntry() const;
        QString entryTitle() const;
        QString entryAvatar() const;
        QString entryGroup() const;
        QString entryUsername() const;
        QString entryUrl() const;
        QString entryNotes() const;
        QStringList entryTags() const;
        QString entryExpiry() const;
        bool entryExpired() const;
        QString entryModified() const;
        int entryAttachmentCount() const;
        bool entryHasPassword() const;
        bool entryHasTotp() const;
        int totpPeriod() const;
        bool passwordRevealAllowed() const;
        bool totpVisible() const;

        // C++ only (not invokable from QML): current value of a secret of the selected entry, for painting.
        QString secretValue(Secret secret) const;
        DatabaseWidget* databaseWidget() const;

        // Requests from QML. Each one goes through the existing DatabaseWidget slot or action.
        Q_INVOKABLE void selectEntry(int row);
        Q_INVOKABLE void editEntry(int row);
        Q_INVOKABLE void copyUsername(int row = -1);
        Q_INVOKABLE void copyPassword(int row = -1);
        Q_INVOKABLE void copyUrl();
        Q_INVOKABLE void copyTotp();
        Q_INVOKABLE void openUrl();
        Q_INVOKABLE void newEntry();
        Q_INVOKABLE void newGroup();
        Q_INVOKABLE void lock();
        Q_INVOKABLE void showAllEntries();
        Q_INVOKABLE void clearSearch();
        Q_INVOKABLE void activateTag(int row);
        Q_INVOKABLE void openReports();
        Q_INVOKABLE void openDatabaseSettings();
        Q_INVOKABLE void openAppearance();
        Q_INVOKABLE void openSettings();
        // Saved-search rows that duplicate the navigation ("All Entries", "Clear Search") are hidden.
        Q_INVOKABLE bool isRedundantTag(int row) const;
        // Image provider id of a group's icon ("group/<uuid>")
        Q_INVOKABLE QString groupIcon(const QModelIndex& index) const;
        // Clears the clipboard now (same as the clipboard timeout expiring)
        Q_INVOKABLE void clearClipboard();

    signals:
        void databaseChanged();
        void listChanged();
        void currentChanged();
        // Mirrors Clipboard::updateCountdown (status text only, never the copied value)
        void clipboardCountdown(int percentage, const QString& message);

    private:
        Entry* currentEntry() const;
        bool selectRow(int row);
        void triggerAction(const char* objectName);
        void emitCurrentChanged();

        QPointer<DatabaseWidget> m_dbWidget;
        QPointer<GroupView> m_groupView;
        QPointer<TagView> m_tagView;
        QPointer<EntryView> m_entryView;
        QuickEntryModel* m_entryModel;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_QUICKBRIDGE_H
