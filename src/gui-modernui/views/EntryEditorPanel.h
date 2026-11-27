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

#ifndef KEEPASSXC_MODERNUI_ENTRYEDITORPANEL_H
#define KEEPASSXC_MODERNUI_ENTRYEDITORPANEL_H

#include <QPointer>
#include <QScopedPointer>
#include <QWidget>

class DatabaseWidget;
class EditWidgetIcons;
class Entry;
class EntryAttachments;
class EntryAttachmentsWidget;
class Group;
class PasswordWidget;
class TagsEdit;
class QButtonGroup;
class QCheckBox;
class QDateTimeEdit;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QStackedWidget;
class QVBoxLayout;

namespace ModernUI
{
    class CustomFieldRow;
    class Theme;

    /**
     * Modern entry editor shown in the details column.
     *
     * Tabs: General (title, username, password, website, tags, expiry, notes), Fields (custom attributes),
     * Attachments and Icon. Attachments and Icon reuse the standard editor's widgets. Auto-type, browser
     * integration and history stay in the standard editor, reachable through "More options".
     *
     * Saving follows EditEntryWidget::commitEntry(): beginUpdate()/endUpdate() on an existing entry
     * (history item and modification time handled by Entry), or a new Entry with a fresh UUID, the
     * database default username and the group's icon, then setGroup(). Database-level saving
     * (auto-save) is triggered by the existing modified signals. The password field is the existing
     * PasswordWidget (masking, reveal, generator, strength). The panel is destroyed when editing ends.
     */
    class EntryEditorPanel : public QWidget
    {
        Q_OBJECT

    public:
        explicit EntryEditorPanel(DatabaseWidget* dbWidget, QWidget* parent = nullptr);
        ~EntryEditorPanel() override;

        void editEntry(Entry* entry);
        void createEntry(Group* parent);

        bool isModified() const;
        bool isCreating() const;
        Entry* entry() const;

    public slots:
        bool save();
        void cancel();

    signals:
        // Editing ended. savedEntry is the saved/created entry, or nullptr when cancelled.
        void finished(Entry* savedEntry);
        void moreOptionsRequested(Entry* entry);

    public:
        // Editor pages, in tab order
        enum class Page
        {
            General,
            Fields,
            Attachments,
            Icon
        };
        void showPage(Page page);
        Page currentPage() const;
        // Adds an editable custom field row (as the "Add field" button does)
        void addField(const QString& name = {}, const QString& value = {}, bool protect = false);

    private:
        void build(const QString& groupName, bool showMoreOptions);
        QWidget* buildGeneralPage(bool showMoreOptions);
        QWidget* buildFieldsPage();
        QWidget* buildAttachmentsPage();
        QWidget* buildIconPage();
        void loadExtras(Entry* source);
        bool validateFields();
        void applyExtras(Entry* entry, bool create);
        void updateTabCounts();
        void markModified();
        void updateHeader();
        void showError(const QString& message);

        QPointer<DatabaseWidget> m_dbWidget;
        QPointer<Entry> m_entry;
        QPointer<Group> m_parent;
        bool m_create = false;
        bool m_modified = false;
        bool m_loading = false;

        QLabel* m_avatar = nullptr;
        QLineEdit* m_title = nullptr;
        QLineEdit* m_username = nullptr;
        PasswordWidget* m_password = nullptr;
        QLineEdit* m_url = nullptr;
        TagsEdit* m_tags = nullptr;
        QCheckBox* m_expires = nullptr;
        QDateTimeEdit* m_expiry = nullptr;
        QPlainTextEdit* m_notes = nullptr;
        QLabel* m_error = nullptr;

        QStackedWidget* m_pages = nullptr;
        QButtonGroup* m_tabs = nullptr;
        QVBoxLayout* m_fieldsLayout = nullptr;
        QLabel* m_fieldsEmpty = nullptr;
        QList<QPointer<CustomFieldRow>> m_fieldRows;
        // Custom attributes managed elsewhere (TOTP settings, passkey data): kept untouched on save
        QStringList m_preservedKeys;
        QScopedPointer<EntryAttachments> m_attachments;
        EntryAttachmentsWidget* m_attachmentsWidget = nullptr;
        EditWidgetIcons* m_icons = nullptr;
        bool m_iconChanged = false;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_ENTRYEDITORPANEL_H
