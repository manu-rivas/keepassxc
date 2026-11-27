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

#include "DatabaseView.h"

#include <QBoxLayout>
#include <QCoreApplication>
#include <QEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QSplitter>
#include <QStackedWidget>
#include <QTimer>

#include "config-keepassx.h"
#include "core/Config.h"
#include "core/Entry.h"
#include "core/Global.h"
#include "core/Group.h"
#include "gui-modernui/InterfaceMode.h"
#include "gui-modernui/components/CategoryListDelegate.h"
#include "gui-modernui/components/Components.h"
#include "gui-modernui/components/CopyToast.h"
#include "gui-modernui/theme/Appearance.h"
#include "gui-modernui/theme/Theme.h"
#include "gui-modernui/views/EntryDetailsPanel.h"
#include "gui-modernui/views/EntryEditorPanel.h"
#include "gui-modernui/views/EntryListPanel.h"
#include "gui-modernui/views/Sidebar.h"
#include "gui/Clipboard.h"
#include "gui/DatabaseWidget.h"
#include "gui/MessageBox.h"
#ifdef KPXC_FEATURE_MODERNUI_QUICK
#include "gui-modernui/quick/QuickBridge.h"
#include "gui-modernui/quick/QuickDatabaseView.h"
#endif
#include "gui/entry/EditEntryWidget.h"
#include "gui/entry/EntryView.h"
#include "gui/group/EditGroupWidget.h"
#include "gui/group/GroupView.h"

namespace ModernUI
{
    DatabaseView* DatabaseView::install(DatabaseWidget* dbWidget,
                                        QBoxLayout* pageLayout,
                                        QWidget* classicView,
                                        GroupView* groupView,
                                        TagView* tagView,
                                        EntryView* entryView)
    {
        Q_ASSERT(dbWidget && pageLayout && classicView && groupView && tagView && entryView);

        auto view = new DatabaseView(dbWidget, groupView, tagView, entryView);
        // The existing unlock page gets Modern styling (style sheet only; no behavior change)
        view->m_unlockWidget = dbWidget->findChild<QWidget*>(QStringLiteral("databaseOpenWidget"));
        if (view->m_unlockWidget) {
            view->m_unlockWidget->setAttribute(Qt::WA_StyledBackground);
        }
        // Existing secondary pages (entry/group editor, history, reports, database settings) get the
        // Modern form styling. Style sheet and palette only: their logic, validation and saving are unchanged.
        for (const auto& name : {QStringLiteral("editEntryWidget"),
                                 QStringLiteral("editEntryHistoryWidget"),
                                 QStringLiteral("editGroupWidget"),
                                 QStringLiteral("reportsDialog"),
                                 QStringLiteral("databaseSettingsDialog")}) {
            if (auto page = dbWidget->findChild<QWidget*>(name, Qt::FindDirectChildrenOnly)) {
                page->setProperty("modernPage", true);
                page->setAttribute(Qt::WA_StyledBackground);
                view->m_secondaryPages << page;
            }
        }
        styleMessageWidgets(dbWidget);
        view->m_appliedDark = -1;
        view->applyTheme();
        classicView->hide();
        pageLayout->addWidget(view);
        // Edge-to-edge columns: drop the page margins inherited from the Classic layout
        if (auto page = classicView->parentWidget(); page && page->layout()) {
            page->layout()->setContentsMargins(0, 0, 0, 0);
            page->layout()->setSpacing(0);
        }
        return view;
    }

    DatabaseView::DatabaseView(DatabaseWidget* dbWidget, GroupView* groupView, TagView* tagView, EntryView* entryView)
        : QWidget(nullptr)
        , m_splitter(new QSplitter(Qt::Horizontal, this))
        , m_sidebar(new Sidebar(dbWidget, groupView, tagView, m_splitter))
        , m_entryList(new EntryListPanel(dbWidget, entryView, m_splitter))
        , m_details(new EntryDetailsPanel(dbWidget, nullptr))
        , m_detailsStack(new QStackedWidget(m_splitter))
        , m_copyToast(new CopyToast(this))
        , m_dbWidget(dbWidget)
        , m_entryView(entryView)
    {
        m_detailsStack->setObjectName(QStringLiteral("modernDetailsStack"));
        m_detailsStack->addWidget(m_details);
        setObjectName(QStringLiteral("modernDatabaseView"));
        setAttribute(Qt::WA_StyledBackground);

        auto layout = new QHBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->addWidget(m_splitter);

#ifdef KPXC_FEATURE_MODERNUI_QUICK
        // Experimental Qt Quick rendering of the three columns. The Widgets columns stay as the fallback when
        // the QML scene cannot be loaded.
        if (currentMode() == InterfaceMode::ModernQuick) {
            auto quick = new QuickDatabaseView(dbWidget, groupView, tagView, entryView, this);
            if (quick->isReady()) {
                m_quickView = quick;
                m_splitter->hide();
                layout->addWidget(quick);
                // "More options" in the Qt Quick editor: the standard editor for the remaining settings
                // "Advanced" in the Qt Quick group editor: the standard group editor (KeeShare, properties)
                connect(quick->bridge(), &QuickBridge::groupMoreOptionsRequested, this, [this](Group* group) {
                    if (group && m_dbWidget && m_dbWidget->groupView()) {
                        m_allowClassicGroupEditor = true;
                        m_dbWidget->groupView()->setCurrentGroup(group);
                        m_dbWidget->switchToGroupEdit();
                    }
                });
                connect(quick->bridge(), &QuickBridge::moreOptionsRequested, this, [this](Entry* entry) {
                    if (entry && m_dbWidget && m_entryView) {
                        m_allowClassicEditor = true;
                        m_entryView->setCurrentEntry(entry);
                        m_dbWidget->switchToEntryEdit();
                    }
                });
            } else {
                qWarning("Modern UI: the Qt Quick view could not be loaded; using the Widgets view.");
                delete quick;
            }
        }
#endif

        m_splitter->setChildrenCollapsible(false);
        m_splitter->setHandleWidth(1);
        m_splitter->addWidget(m_sidebar);
        m_splitter->addWidget(m_entryList);
        m_splitter->addWidget(m_detailsStack);
        m_splitter->setStretchFactor(0, 0);
        m_splitter->setStretchFactor(1, 0);
        m_splitter->setStretchFactor(2, 1);
        m_splitter->setSizes({Metrics::SidebarWidth, Metrics::EntryListWidth, 600});
        // Column widths are a per-machine preference, separate from the Classic splitter state
        m_splitter->restoreState(config()->get(Config::GUI_ModernSplitterState).toByteArray());
        connect(m_splitter, &QSplitter::splitterMoved, this, [this] {
            config()->set(Config::GUI_ModernSplitterState, m_splitter->saveState());
        });

        // Logical tab order: sidebar -> entries -> details
        setTabOrder(groupView, m_entryList->listView());

        // Entry editing happens in the Modern editor; the standard editor is used for "More options".
        connect(dbWidget, &QStackedWidget::currentChanged, this, &DatabaseView::interceptClassicEditor);
        connect(entryView->selectionModel(), &QItemSelectionModel::currentChanged, this, [this] {
            QTimer::singleShot(0, this, &DatabaseView::onSelectionChanged);
        });
        // Locking or replacing the database ends editing without saving (no secrets left in widgets)
        auto endEditing = [this] {
            if (m_editor) {
                closeEditor(nullptr);
            }
        };
        connect(dbWidget, &DatabaseWidget::databaseLockRequested, this, endEditing);
        connect(dbWidget, &DatabaseWidget::databaseReplaced, this, endEditing);

        // Copy feedback: mirrors the existing clipboard clear countdown (status text only, never the value)
        if (!m_quickView) { // the Qt Quick view has its own toast
            connect(clipboard(), &Clipboard::updateCountdown, m_copyToast, &CopyToast::showCountdown);
        }

        // Appearance panel changes (accent, density, corners, custom theme) apply live
        connect(Appearance::notifier(), &AppearanceNotifier::changed, this, &DatabaseView::applyTheme);

        applyTheme();
    }

    EntryEditorPanel* DatabaseView::editor() const
    {
        return m_editor;
    }

    QuickDatabaseView* DatabaseView::quickView() const
    {
        return m_quickView;
    }

    bool DatabaseView::interceptClassicGroupEditor()
    {
#ifdef KPXC_FEATURE_MODERNUI_QUICK
        auto groupEditor = qobject_cast<EditGroupWidget*>(
            m_dbWidget->findChild<QWidget*>(QStringLiteral("editGroupWidget"), Qt::FindDirectChildrenOnly));
        if (!m_quickView || !groupEditor) {
            return false;
        }
        if (m_dbWidget->currentWidget() != groupEditor) {
            if (m_dbWidget->currentMode() == DatabaseWidget::Mode::ViewMode) {
                m_allowClassicGroupEditor = false;
            }
            return false;
        }
        if (m_allowClassicGroupEditor) {
            return true; // "Advanced" explicitly asked for the standard group editor
        }

        // Redirect Edit/New/Clone group (toolbar, menus, shortcuts) to the Qt Quick group editor.
        // EditGroupWidget does not expose the group it loaded: an edit is always of the current group
        // (DatabaseWidget::switchToGroupEdit()), a new group has an empty name, a clone has its copied name.
        const bool create =
            groupEditor->headlineLabel()->text() == QCoreApplication::translate("EditGroupWidget", "Add group");
        auto nameEdit = groupEditor->findChild<QLineEdit*>(QStringLiteral("editName"));
        const bool clone = create && nameEdit && !nameEdit->text().isEmpty();
        Group* current = m_dbWidget->currentGroup();
        auto bridge = m_quickView->bridge();
        groupEditor->clear();
        if (clone) {
            // Confirm the clone through the standard path (it is attached to its parent and selected), then
            // edit it; cancelling the Qt Quick editor removes it again.
            m_dbWidget->switchToMainView(true);
            bridge->openGroupEditor(m_dbWidget->currentGroup(), true);
        } else if (create) {
            m_dbWidget->switchToMainView(false); // discards the pending new group
            bridge->openGroupCreator(current);
        } else {
            m_dbWidget->switchToMainView(false);
            bridge->openGroupEditor(current);
        }
        return true;
#else
        return false;
#endif
    }

    void DatabaseView::interceptClassicEditor()
    {
        if (!m_dbWidget) {
            return;
        }
        if (interceptClassicGroupEditor()) {
            return;
        }
        auto classicEditor = qobject_cast<EditEntryWidget*>(
            m_dbWidget->findChild<QWidget*>(QStringLiteral("editEntryWidget"), Qt::FindDirectChildrenOnly));
        if (!classicEditor || m_dbWidget->currentWidget() != classicEditor) {
            if (m_dbWidget->currentMode() == DatabaseWidget::Mode::ViewMode) {
                m_allowClassicEditor = false;
            }
            return;
        }
        if (m_allowClassicEditor) {
            return; // "More options" explicitly asked for the full standard editor
        }

        // Redirect New/Edit (toolbar, menus, shortcuts, double-click) to the Modern editor.
        Entry* entry = classicEditor->currentEntry();
        const bool create = entry && !entry->group();
        Group* parent = m_dbWidget->currentGroup();
        classicEditor->clear(); // do not leave the loaded entry (incl. password) in the hidden editor
        m_dbWidget->switchToMainView(false); // discards a pending new entry, commits nothing
#ifdef KPXC_FEATURE_MODERNUI_QUICK
        if (m_quickView) {
            if (create && parent) {
                m_quickView->bridge()->openCreator(parent);
            } else if (entry && entry->group()) {
                m_quickView->bridge()->openEditor(entry);
            }
            return;
        }
#endif
        if (create && parent) {
            openCreator(parent);
        } else if (entry && entry->group()) {
            openEditor(entry);
        }
    }

    void DatabaseView::openEditor(Entry* entry)
    {
        auto editor = new EntryEditorPanel(m_dbWidget, m_detailsStack);
        editor->editEntry(entry);
        showEditor(editor);
    }

    void DatabaseView::openCreator(Group* parent)
    {
        auto editor = new EntryEditorPanel(m_dbWidget, m_detailsStack);
        editor->createEntry(parent);
        showEditor(editor);
    }

    void DatabaseView::showEditor(EntryEditorPanel* editor)
    {
        if (m_editor) {
            closeEditor(nullptr);
        }
        m_editor = editor;
        m_detailsStack->addWidget(editor);
        m_detailsStack->setCurrentWidget(editor);
        connect(editor, &EntryEditorPanel::finished, this, &DatabaseView::closeEditor);
        connect(editor, &EntryEditorPanel::moreOptionsRequested, this, &DatabaseView::openClassicEditor);
        refreshIcons(editor, Theme::forPanel(ColorRole::Details));
    }

    void DatabaseView::closeEditor(Entry* select)
    {
        if (auto editor = m_editor.data()) {
            m_editor.clear();
            m_detailsStack->setCurrentWidget(m_details);
            m_detailsStack->removeWidget(editor);
            editor->hide();
            editor->deleteLater(); // drops the field buffers, including the password
        }
        if (select && m_entryView) {
            m_entryView->setCurrentEntry(select);
            m_entryList->listView()->setFocus();
        }
    }

    void DatabaseView::onSelectionChanged()
    {
        if (!m_editor || !m_dbWidget) {
            return;
        }
        auto current = m_dbWidget->currentSelectedEntry();
        if (!m_editor->isCreating() && current == m_editor->entry()) {
            return;
        }
        // The user moved to another entry while editing
        if (m_editor->isModified()) {
            auto result = MessageBox::question(this,
                                               tr("Save changes?"),
                                               tr("You have unsaved changes to the entry you were editing."),
                                               MessageBox::Save | MessageBox::Discard,
                                               MessageBox::Save);
            if (result == MessageBox::Save) {
                auto selected = current;
                if (m_editor->save()) {
                    // save() closed the editor and selected the saved entry; honor the user's choice
                    if (selected && m_entryView) {
                        m_entryView->setCurrentEntry(selected);
                    }
                    return;
                }
            }
        }
        closeEditor(nullptr);
    }

    void DatabaseView::openClassicEditor(Entry* entry)
    {
        if (!m_editor || !entry || !m_dbWidget || !m_entryView) {
            return;
        }
        if (m_editor->isModified() && !m_editor->save()) {
            return;
        }
        closeEditor(nullptr);
        m_allowClassicEditor = true;
        m_entryView->setCurrentEntry(entry);
        m_dbWidget->switchToEntryEdit();
    }

    void DatabaseView::changeEvent(QEvent* event)
    {
        QWidget::changeEvent(event);
        if (event->type() == QEvent::PaletteChange || event->type() == QEvent::StyleChange) {
            // Application::applyTheme() changes the palette before it updates isDarkTheme();
            // evaluate the appearance once that call has completed.
            QTimer::singleShot(0, this, &DatabaseView::applyTheme);
        }
    }

    void DatabaseView::applyTheme()
    {
        const auto theme = Theme::current();
        // Key: light/dark plus the Appearance revision (bumped on every saved customization)
        const int key = (Appearance::revision() << 1) | (theme.isDark() ? 1 : 0);
        // Re-applying a style sheet triggers Style/PaletteChange events; only act on real appearance changes.
        if (m_applyingTheme || key == m_appliedDark) {
            return;
        }
        m_applyingTheme = true;
        m_appliedDark = key;
        setStyleSheet(theme.styleSheet());
        refreshIcons(this, theme);
        if (m_unlockWidget) {
            m_unlockWidget->setStyleSheet(theme.styleSheet());
        }
        const auto& colors = theme.colors();
        for (const auto& page : asConst(m_secondaryPages)) {
            if (!page) {
                continue;
            }
            page->setStyleSheet(theme.styleSheet());
            // The category list paints its selection from the palette (custom proxy style), not from QSS
            for (auto list : page->findChildren<QListWidget*>(QStringLiteral("categoryList"))) {
                auto palette = list->palette();
                palette.setColor(QPalette::Active, QPalette::Highlight, colors.surfaceSelected);
                palette.setColor(QPalette::Inactive, QPalette::Highlight, colors.surfaceSelectedInactive);
                palette.setColor(QPalette::HighlightedText, colors.textPrimary);
                palette.setColor(QPalette::Text, colors.textPrimary);
                list->setPalette(palette);
                // Compact Modern rows instead of large stacked icons (presentation only)
                CategoryListDelegate::install(list, theme);
            }
        }
        // User panel colors (Appearance panel): each customized area gets the sheet of its derived theme,
        // which takes precedence over the inherited one for that subtree.
        const QList<QPair<QWidget*, ColorRole>> panels = {
            {m_sidebar, ColorRole::Sidebar}, {m_entryList, ColorRole::List}, {m_detailsStack, ColorRole::Details}};
        for (const auto& [panel, role] : panels) {
            panel->setStyleSheet(Theme::isPanelCustomized(role) ? Theme::forPanel(role).styleSheet() : QString());
            refreshIcons(panel, Theme::forPanel(role));
        }
        m_sidebar->applyTheme(Theme::forPanel(ColorRole::Sidebar));
        m_entryList->applyTheme(Theme::forPanel(ColorRole::List));
        m_details->applyTheme(Theme::forPanel(ColorRole::Details));
        m_copyToast->applyTheme(theme);
#ifdef KPXC_FEATURE_MODERNUI_QUICK
        if (m_quickView) {
            QuickDatabaseView::refreshTheme();
        }
#endif
        m_applyingTheme = false;
    }
} // namespace ModernUI
