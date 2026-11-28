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
#include <QPointF>
#include <QPointer>
#include <QStringList>

#include "QuickContextMenu.h"
#include "QuickDatabaseSettings.h"
#include "QuickEntryEditor.h"
#include "QuickGroupEditor.h"
#include "QuickGroupListModel.h"
#include "QuickPasswordGenerator.h"
#include "QuickReports.h"
#include "QuickSettings.h"
#include "QuickThemeEditor.h"

class DatabaseWidget;
class QTimer;
class Entry;
class EntryView;
class Group;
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
        // The group tree as the list the sidebar shows (see QuickGroupListModel)
        Q_PROPERTY(ModernUI::QuickGroupListModel* groupList READ groupList CONSTANT)
        Q_PROPERTY(QItemSelectionModel* groupSelectionModel READ groupSelectionModel CONSTANT)
        Q_PROPERTY(QAbstractItemModel* tagModel READ tagModel CONSTANT)
        Q_PROPERTY(QString databaseName READ databaseName NOTIFY databaseChanged)
        // The root group is not a row of the group tree (its groups are the first level): it has a row of
        // its own above them, for the entries that are in no group
        Q_PROPERTY(QString rootGroupName READ rootGroupName NOTIFY databaseChanged)
        Q_PROPERTY(bool rootGroupSelected READ rootGroupSelected NOTIFY listChanged)
        Q_PROPERTY(QString listTitle READ listTitle NOTIFY listChanged)
        Q_PROPERTY(bool searchActive READ searchActive NOTIFY listChanged)
        Q_PROPERTY(bool allEntriesActive READ allEntriesActive NOTIFY listChanged)
        // Row of the tag or saved search the list shows right now, -1 for none
        Q_PROPERTY(int activeTagRow READ activeTagRow NOTIFY listChanged)
        // The list shows the favorites (entries with the tag "Favorite")
        Q_PROPERTY(bool favoritesActive READ favoritesActive NOTIFY listChanged)
        // Order of the list: "title" | "username" | "group" | "modified" | "created" | "manual" (as stored in the
        // group) | "other" (a column only the Classic table has)
        Q_PROPERTY(QString sortKey READ sortKey NOTIFY sortChanged)
        Q_PROPERTY(bool sortDescending READ sortDescending NOTIFY sortChanged)
        // Entries that have expired or expire soon, found when the database was unlocked (0: no notice)
        Q_PROPERTY(int expiringCount READ expiringCount NOTIFY expiringChanged)
        // Entries just moved to the recycle bin that can still be put back (0: no notice)
        Q_PROPERTY(int recycledCount READ recycledCount NOTIFY recycledChanged)
        Q_PROPERTY(int currentRow READ currentRow NOTIFY currentChanged)
        Q_PROPERTY(bool hasEntry READ hasEntry NOTIFY currentChanged)
        Q_PROPERTY(QString entryTitle READ entryTitle NOTIFY currentChanged)
        Q_PROPERTY(QString entryAvatar READ entryAvatar NOTIFY currentChanged)
        Q_PROPERTY(QString entryGroup READ entryGroup NOTIFY currentChanged)
        Q_PROPERTY(QString entryUsername READ entryUsername NOTIFY currentChanged)
        Q_PROPERTY(QString entryUrl READ entryUrl NOTIFY currentChanged)
        Q_PROPERTY(QString entryNotes READ entryNotes NOTIFY currentChanged)
        // Without the favorite tag, which is shown as a star
        Q_PROPERTY(QStringList entryTags READ entryTags NOTIFY currentChanged)
        Q_PROPERTY(bool entryFavorite READ entryFavorite NOTIFY currentChanged)
        // Colors chosen for tags {tag: "#rrggbb"} (database custom data KPXC_MODERNUI_TAG_COLORS)
        Q_PROPERTY(QVariantMap tagColors READ tagColors NOTIFY databaseChanged)
        Q_PROPERTY(QString entryExpiry READ entryExpiry NOTIFY currentChanged)
        Q_PROPERTY(bool entryExpired READ entryExpired NOTIFY currentChanged)
        Q_PROPERTY(QString entryModified READ entryModified NOTIFY currentChanged)
        Q_PROPERTY(int entryAttachmentCount READ entryAttachmentCount NOTIFY currentChanged)
        Q_PROPERTY(bool entryHasPassword READ entryHasPassword NOTIFY currentChanged)
        Q_PROPERTY(bool entryHasTotp READ entryHasTotp NOTIFY currentChanged)
        Q_PROPERTY(int totpPeriod READ totpPeriod NOTIFY currentChanged)
        Q_PROPERTY(bool passwordRevealAllowed READ passwordRevealAllowed NOTIFY currentChanged)
        Q_PROPERTY(bool totpVisible READ totpVisible NOTIFY currentChanged)
        // The open editing session, or null
        Q_PROPERTY(ModernUI::QuickEntryEditor* editor READ editor NOTIFY editorChanged)
        Q_PROPERTY(ModernUI::QuickPasswordGenerator* generator READ generator CONSTANT)
        Q_PROPERTY(ModernUI::QuickGroupEditor* groupEditor READ groupEditor NOTIFY groupEditorChanged)
        // Full page shown over the entry list and details ("", "reports", "databaseSettings", "settings")
        Q_PROPERTY(QString page READ page NOTIFY pageChanged)
        Q_PROPERTY(ModernUI::QuickReports* reports READ reports NOTIFY pageChanged)
        Q_PROPERTY(ModernUI::QuickDatabaseSettings* databaseSettings READ databaseSettings NOTIFY pageChanged)
        Q_PROPERTY(ModernUI::QuickSettings* settings READ settings NOTIFY pageChanged)
        Q_PROPERTY(ModernUI::QuickThemeEditor* appearance READ appearance NOTIFY pageChanged)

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
                    int imageKey,
                    QObject* parent = nullptr);

        QAbstractItemModel* entryModel() const;
        QAbstractItemModel* groupModel() const;
        QuickGroupListModel* groupList() const;
        QItemSelectionModel* groupSelectionModel() const;
        QAbstractItemModel* tagModel() const;
        QString databaseName() const;
        QString rootGroupName() const;
        bool rootGroupSelected() const;
        QString listTitle() const;
        bool searchActive() const;
        bool allEntriesActive() const;
        int activeTagRow() const;
        bool favoritesActive() const;
        QString sortKey() const;
        bool sortDescending() const;
        bool entryFavorite() const;
        // The tag that marks a favorite: an ordinary tag, so the database stays readable everywhere
        static QString favoriteTag();
        int expiringCount() const;
        int recycledCount() const;
        int currentRow() const;
        bool hasEntry() const;
        QString entryTitle() const;
        QString entryAvatar() const;
        QString entryGroup() const;
        QString entryUsername() const;
        QString entryUrl() const;
        QString entryNotes() const;
        QStringList entryTags() const;
        QVariantMap tagColors() const;
        QString entryExpiry() const;
        bool entryExpired() const;
        QString entryModified() const;
        int entryAttachmentCount() const;
        bool entryHasPassword() const;
        bool entryHasTotp() const;
        int totpPeriod() const;
        bool passwordRevealAllowed() const;
        bool totpVisible() const;

        QuickEntryEditor* editor() const;
        QString page() const;
        QuickReports* reports() const;
        QuickDatabaseSettings* databaseSettings() const;
        QuickSettings* settings() const;
        QuickThemeEditor* appearance() const;
        int imageKey() const;
        QuickPasswordGenerator* generator() const;
        // Start editing in the Qt Quick editor (called when New/Edit is requested anywhere)
        void openEditor(Entry* entry);
        void openCreator(Group* parent);
        void closeEditor(Entry* select);

        QuickGroupEditor* groupEditor() const;
        // Group editing in the Qt Quick editor. discardOnCancel: `group` is a fresh clone not yet confirmed.
        void openGroupEditor(Group* group, bool discardOnCancel = false);
        void openGroupCreator(Group* parent);
        void closeGroupEditor(Group* select);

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
        // Index of the root group in groupModel (invalid without a database)
        Q_INVOKABLE QModelIndex rootGroupIndex() const;
        Q_INVOKABLE void selectRootGroup();
        Q_INVOKABLE void showAllEntries();
        Q_INVOKABLE void showFavorites();
        // Adds the favorite tag to the selected entry, or removes it
        Q_INVOKABLE void toggleFavorite();
        // key: "title" | "username" | "group" | "modified" | "created" (sorts the existing entry view)
        Q_INVOKABLE void setSort(const QString& key, bool descending);
        Q_INVOKABLE void showExpiring();
        Q_INVOKABLE void dismissExpiring();
        Q_INVOKABLE void undoRecycle();
        Q_INVOKABLE void dismissRecycled();
        Q_INVOKABLE void clearSearch();
        Q_INVOKABLE void activateTag(int row);
        Q_INVOKABLE void openReports();
        Q_INVOKABLE void openDatabaseSettings();
        Q_INVOKABLE void openAppearance();
        Q_INVOKABLE void openSettings();
        Q_INVOKABLE void closePage();
        // Saved-search rows that duplicate the navigation ("All Entries", "Clear Search") are hidden.
        Q_INVOKABLE bool isRedundantTag(int row) const;
        // Kind of a row of the tag model: "tag" | "search" (saved search) | "default"
        Q_INVOKABLE QString tagKind(int row) const;
        // "" removes the color; only tags used in the database and "#rrggbb" colors are stored
        Q_INVOKABLE void setTagColor(const QString& tag, const QString& color);
        // Native color dialog; returns "" when cancelled
        Q_INVOKABLE QString pickTagColor(const QString& tag, const QString& current);
        // As TagView's context menu: removes a tag from every entry (after confirmation) or a saved search
        Q_INVOKABLE void removeTagRow(int row);
        // Image provider id of a group's icon ("group/<uuid>")
        Q_INVOKABLE QString groupIcon(const QModelIndex& index) const;
        // "#rrggbb" or empty (QuickGroupEditor::groupColor)
        Q_INVOKABLE QString groupColor(const QModelIndex& index) const;
        // Clears the clipboard now (same as the clipboard timeout expiring)
        Q_INVOKABLE void clearClipboard();
        // Existing context menus of the main window, at the mouse position
        // scenePos: where the Qt Quick menu opens (the click, in scene coordinates); negative = at the cursor
        Q_INVOKABLE void showEntryContextMenu(int row, const QPointF& scenePos = QPointF(-1, -1));
        Q_INVOKABLE void showGroupContextMenu(const QModelIndex& index, const QPointF& scenePos = QPointF(-1, -1));
        // The Qt Quick context menu (a mirror of MainWindow's menu) picked an item, or closed
        Q_INVOKABLE void triggerMenuItem(int id);
        Q_INVOKABLE void contextMenuClosed();
        // Group expansion is stored in the database (Group::isExpanded), as the Classic GroupView does
        Q_INVOKABLE bool isGroupExpanded(const QModelIndex& index) const;
        Q_INVOKABLE void setGroupExpanded(const QModelIndex& index, bool expanded);
        // Drag and drop of an entry onto a group, through the existing GroupModel drop handling
        Q_INVOKABLE bool moveEntryToGroup(int row, const QModelIndex& group, bool copy = false);
        // Type-ahead: first row at or after `from` whose title starts with `prefix` (case-insensitive), or -1
        Q_INVOKABLE int findRow(const QString& prefix, int from) const;

    signals:
        void databaseChanged();
        void listChanged();
        void sortChanged();
        void expiringChanged();
        void recycledChanged();
        void currentChanged();
        // Mirrors Clipboard::updateCountdown (status text only, never the copied value)
        void clipboardCountdown(int percentage, const QString& message);
        void editorChanged();
        void groupEditorChanged();
        void pageChanged();
        // Show the Qt Quick context menu with these items (see QuickContextMenu)
        void contextMenuRequested(const QVariantList& items, const QPointF& scenePos);
        // Close the Qt Quick context menu (the database locks or is replaced)
        void contextMenuDismissed();
        // The group editor asked for the standard group editor (KeeShare, restriction key, properties)
        void groupMoreOptionsRequested(Group* group);
        // The editor asked for the standard editor (auto-type, attachments, icon, history...)
        void moreOptionsRequested(Entry* entry);

    private:
        Entry* currentEntry() const;
        Group* groupAt(const QModelIndex& index) const;
        void keepUnsavedEdits(const QString& reason);
        bool selectRow(int row);
        void triggerAction(const char* objectName);
        void emitCurrentChanged();
        // The entries of the subgroups of the selected group, listed with its own (see .cpp)
        void listSubgroups();
        QList<Entry*> listedEntries() const;
        bool m_listingSubgroups = false;
        bool m_subgroupsPending = false;
        QPointer<Group> m_subgroupsOf;
        QPointer<Entry> m_currentBeforeReset;
        bool m_resetSeen = false;
        void startEditor(QuickEntryEditor* editor);
        void onSelectionWhileEditing();
        void onGroupSelectionWhileEditing();
        void startGroupEditor(QuickGroupEditor* editor);

        QPointer<DatabaseWidget> m_dbWidget;
        QPointer<GroupView> m_groupView;
        QPointer<TagView> m_tagView;
        QPointer<EntryView> m_entryView;
        QuickEntryModel* m_entryModel;
        QuickGroupListModel* m_groupList;
        QuickPasswordGenerator* m_generator;
        int m_imageKey;
        QPointer<QuickEntryEditor> m_editor;
        void expiringAfterUnlock();
        void watchRecycleBin();
        void entryRecycled(Entry* entry);
        QString m_expiringSearch;
        int m_expiringCount = 0;
        QPointer<Group> m_recycleBin;
        bool m_recycleBinSeen = false;
        QList<QPointer<Entry>> m_recycled;
        QTimer* m_recycledTimer = nullptr;
        bool m_askingToKeepEdits = false;
        QPointer<QuickGroupEditor> m_groupEditor;
        QString m_page;
        QPointer<QuickReports> m_reports;
        QPointer<QuickDatabaseSettings> m_databaseSettings;
        QPointer<QuickSettings> m_settings;
        QPointer<QuickThemeEditor> m_appearance;
        QuickContextMenu* m_contextMenu;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_QUICKBRIDGE_H
