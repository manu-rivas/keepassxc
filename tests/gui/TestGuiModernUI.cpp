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

#include <QAction>
#include <QApplication>
#include <QButtonGroup>
#include <QCheckBox>
#include <QDir>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QMouseEvent>
#include <QPointer>
#include <QPushButton>
#include <QSignalSpy>
#include <QSplitter>
#include <QTemporaryDir>
#include <QTest>
#include <QToolBar>
#include <QToolButton>
#include <cmath>

#include "config-keepassx-tests.h"
#include "core/Config.h"
#include "core/Entry.h"
#include "core/EntryAttachments.h"
#include "core/EntryAttributes.h"
#include "core/Group.h"
#include "core/Metadata.h"
#include "core/Totp.h"
#include "crypto/Crypto.h"
#include "gui-modernui/InterfaceMode.h"
#include "gui-modernui/components/CategoryListDelegate.h"
#include "gui-modernui/components/CopyToast.h"
#include "gui-modernui/components/EntryListDelegate.h"
#include "gui-modernui/components/FieldRow.h"
#include "gui-modernui/components/TotpRing.h"
#include "gui-modernui/theme/Appearance.h"
#include "gui-modernui/theme/Theme.h"
#include "gui-modernui/views/AppearanceDialog.h"
#include "gui-modernui/views/EntryEditorPanel.h"
#include "gui/Application.h"
#include "gui/Clipboard.h"
#include "gui/DatabaseTabWidget.h"
#include "gui/DatabaseWidget.h"
#include "gui/EditWidgetIcons.h"
#include "gui/MainWindow.h"
#include "gui/MessageWidget.h"
#include "gui/PasswordGeneratorWidget.h"
#include "gui/PasswordWidget.h"
#include "gui/SearchWidget.h"
#include "gui/entry/EditEntryWidget.h"
#include "gui/entry/EntryAttachmentsWidget.h"
#include "gui/entry/EntryView.h"
#include "gui/group/GroupView.h"
#include "gui/tag/TagView.h"
#include "util/TemporaryFile.h"

/**
 * Modern UI GUI tests. Synthetic database only.
 *
 * Set KPXC_MODERNUI_SCREENSHOT_DIR to also write off-screen renderings of the
 * main window (light and dark) for visual review. Rendering uses
 * QWidget::grab(), never a screen capture.
 */
class TestGuiModernUI : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void cleanupTestCase();

    void testModernViewInstalled();
    void testSelectionIsShared();
    void testPasswordMaskedUntilRevealed();
    void testRevealedPasswordClearedOnSelectionChange();
    void testLockClearsDetails();
    void testToolbarChrome();
    void testAttachmentsReuseExistingWidget();
    void testColumnWidthsPersisted();
    void testUnlockScreenStyled();
    void testSidebarHasNoDuplicates();
    void testQuickCopyButtons();
    void testShortcutToolTips();
    void testModernEditorReplacesClassicEditor();
    void testModernEditorSavesWithHistory();
    void testModernEditorCreatesEntry();
    void testModernEditorKeepsPasskey();
    void testModernEditorClosedOnLock();
    void testMoreOptionsOpensClassicEditor();
    void testMessageWidgetStyled();
    void testAppearancePersistsAndApplies();
    void testAccentContrast();
    void testAppearanceDensityChangesRowHeight();
    void testCustomStyleSheet();
    void testAppearanceDialog();
    void testPanelColors();
    void testPaletteAndCustomAccent();
    void testSwitchesBetweenLightAndDark();
    void testModernEditorTabs();
    void testPasswordGeneratorStyled();
    void testCopyToast();
    void testTotpRing();
    void testEmptyStateActions();
    void testScreenshots();

private:
    QList<QLabel*> labelsShowing(const QString& text) const;
    void selectEntry(const QString& title);
    QListView* modernList() const;

    QScopedPointer<MainWindow> m_mainWindow;
    QPointer<DatabaseTabWidget> m_tabWidget;
    QPointer<DatabaseWidget> m_dbWidget;
    TemporaryFile m_dbFile;
};

void TestGuiModernUI::initTestCase()
{
    QVERIFY(Crypto::init());
    Config::createConfigFromFile(TemporaryFile::createTempConfigFile(), {});
    QLocale::setDefault(QLocale::c());
    Application::bootstrap();

    // Force Modern mode for this process (as --ui=modern does); nothing is persisted.
    ModernUI::StartupResult result;
    QVERIFY(ModernUI::resolveStartupMode(QStringLiteral("modern"), result));
    QVERIFY(ModernUI::currentMode() == ModernUI::InterfaceMode::Modern);

    m_mainWindow.reset(new MainWindow());
    m_tabWidget = m_mainWindow->findChild<DatabaseTabWidget*>("tabWidget");
    m_mainWindow->resize(1280, 800);
    m_mainWindow->show();
}

void TestGuiModernUI::init()
{
    config()->resetToDefaults();
    config()->set(Config::AutoSaveAfterEveryChange, false);
    config()->set(Config::AutoSaveOnExit, false);
    config()->set(Config::Security_QuickUnlock, false);
    config()->set(Config::GUI_ShowExpiredEntriesOnDatabaseUnlock, false);
    config()->set(Config::UpdateCheckMessageShown, true);
    ModernUI::Appearance::reload(); // drop customizations left by a previous test

    QVERIFY(m_dbFile.copyFromFile(QDir(KEEPASSX_TEST_DATA_DIR).absoluteFilePath("ModernUIDemo.kdbx")));
    m_mainWindow->openDatabase(m_dbFile.fileName(), QStringLiteral("a"));
    QTRY_VERIFY(m_tabWidget->currentDatabaseWidget());
    m_dbWidget = m_tabWidget->currentDatabaseWidget();
    QTRY_VERIFY_WITH_TIMEOUT(!m_dbWidget->isLocked(), 15000);
    QApplication::processEvents();
}

void TestGuiModernUI::cleanup()
{
    if (m_dbWidget) {
        m_dbWidget->database()->markAsClean();
    }
    QVERIFY(m_tabWidget->closeAllDatabaseTabs());
    QApplication::processEvents();
    m_dbFile.remove();
}

void TestGuiModernUI::cleanupTestCase()
{
    m_mainWindow.reset();
}

QListView* TestGuiModernUI::modernList() const
{
    return m_dbWidget->findChild<QListView*>("modernEntryList");
}

QList<QLabel*> TestGuiModernUI::labelsShowing(const QString& text) const
{
    QList<QLabel*> matches;
    for (auto label : m_mainWindow->findChildren<QLabel*>()) {
        if (label->text().contains(text)) {
            matches << label;
        }
    }
    return matches;
}

void TestGuiModernUI::selectEntry(const QString& title)
{
    m_dbWidget->search(QStringLiteral("*"));
    auto list = modernList();
    QVERIFY(list);
    auto model = list->model();
    for (int row = 0; row < model->rowCount(); ++row) {
        const auto index = model->index(row, list->modelColumn());
        if (index.data().toString() == title) {
            list->setCurrentIndex(index);
            QApplication::processEvents();
            return;
        }
    }
    QFAIL(qPrintable(QStringLiteral("Entry not found: %1").arg(title)));
}

void TestGuiModernUI::testModernViewInstalled()
{
    auto modernView = m_dbWidget->findChild<QWidget*>("modernDatabaseView");
    QVERIFY(modernView);
    QTRY_VERIFY(modernView->isVisible());

    // Classic entry view stays alive (model/selection source) but is not shown
    QVERIFY(m_dbWidget->entryView());
    QVERIFY(!m_dbWidget->entryView()->isVisible());

    // Existing group view is reused inside the Modern sidebar
    auto sidebar = m_dbWidget->findChild<QWidget*>("modernSidebar");
    QVERIFY(sidebar);
    QCOMPARE(m_dbWidget->groupView()->parentWidget(), sidebar);
    QVERIFY(m_dbWidget->groupView()->isVisible());

    // List shares model and selection with the Classic view
    auto list = modernList();
    QVERIFY(list);
    QCOMPARE(list->model(), m_dbWidget->entryView()->model());
    QCOMPARE(list->selectionModel(), m_dbWidget->entryView()->selectionModel());
}

void TestGuiModernUI::testSelectionIsShared()
{
    selectEntry(QStringLiteral("Demo Bank"));
    auto entry = m_dbWidget->currentSelectedEntry();
    QVERIFY(entry);
    QCOMPARE(entry->title(), QStringLiteral("Demo Bank"));
    QVERIFY(!labelsShowing(QStringLiteral("Demo Bank")).isEmpty());
}

void TestGuiModernUI::testPasswordMaskedUntilRevealed()
{
    selectEntry(QStringLiteral("Demo Bank"));
    auto entry = m_dbWidget->currentSelectedEntry();
    QVERIFY(entry);
    const auto password = entry->password();
    QVERIFY(!password.isEmpty());
    const QString pin = entry->attributes()->value(QStringLiteral("PIN"));

    // Masked by default (Security_HidePasswordPreviewPanel defaults to true)
    QVERIFY(labelsShowing(password).isEmpty());
    QVERIFY(labelsShowing(pin).isEmpty());

    // Never exposed through tooltips or accessible text
    for (auto widget : m_mainWindow->findChildren<QWidget*>()) {
        QVERIFY(!widget->toolTip().contains(password));
        QVERIFY(!widget->accessibleName().contains(password));
        QVERIFY(!widget->accessibleDescription().contains(password));
    }

    QToolButton* showPassword = nullptr;
    for (auto button : m_dbWidget->findChildren<QToolButton*>()) {
        if (button->accessibleName() == QStringLiteral("Show Password")) {
            showPassword = button;
        }
    }
    QVERIFY(showPassword);
    showPassword->click();
    QCOMPARE(labelsShowing(password).size(), 1);
    showPassword->click();
    QVERIFY(labelsShowing(password).isEmpty());
}

void TestGuiModernUI::testRevealedPasswordClearedOnSelectionChange()
{
    selectEntry(QStringLiteral("Demo Bank"));
    const auto password = m_dbWidget->currentSelectedEntry()->password();
    for (auto button : m_dbWidget->findChildren<QToolButton*>()) {
        if (button->accessibleName() == QStringLiteral("Show Password")) {
            button->click();
        }
    }
    QCOMPARE(labelsShowing(password).size(), 1);

    selectEntry(QStringLiteral("Email"));
    QTRY_VERIFY(labelsShowing(password).isEmpty());

    // Coming back starts masked again
    selectEntry(QStringLiteral("Demo Bank"));
    QTRY_VERIFY(labelsShowing(password).isEmpty());
}

void TestGuiModernUI::testLockClearsDetails()
{
    selectEntry(QStringLiteral("Demo Bank"));
    const auto password = m_dbWidget->currentSelectedEntry()->password();
    for (auto button : m_dbWidget->findChildren<QToolButton*>()) {
        if (button->accessibleName() == QStringLiteral("Show Password")) {
            button->click();
        }
    }
    QCOMPARE(labelsShowing(password).size(), 1);

    QVERIFY(m_dbWidget->lock());
    QTRY_VERIFY(m_dbWidget->isLocked());
    QTRY_VERIFY(labelsShowing(password).isEmpty());
    QVERIFY(m_dbWidget->findChildren<ModernUI::FieldRow*>().isEmpty());
}

void TestGuiModernUI::testToolbarChrome()
{
    auto toolBar = m_mainWindow->findChild<QToolBar*>("toolBar");
    QVERIFY(toolBar);
    QVERIFY(toolBar->property("modernChrome").toBool());

    auto actionNames = QStringList();
    bool hasSearch = false;
    for (auto action : toolBar->actions()) {
        actionNames << action->objectName();
        hasSearch |= qobject_cast<SearchWidget*>(toolBar->widgetForAction(action)) != nullptr;
    }
    QVERIFY(hasSearch);
    auto searchWidget = m_mainWindow->findChild<SearchWidget*>();
    QVERIFY(searchWidget);
    QVERIFY(searchWidget->maximumWidth() <= 600);
    QVERIFY(actionNames.contains("actionEntryNew"));
    QVERIFY(actionNames.contains("actionLockDatabaseToolbar"));
    QVERIFY(!actionNames.contains("actionEntryDelete"));

    // Removed from the toolbar only: still available with its shortcut
    auto deleteAction = m_mainWindow->findChild<QAction*>("actionEntryDelete");
    QVERIFY(deleteAction);
    QVERIFY(!deleteAction->associatedObjects().isEmpty());

    // Re-applying settings keeps the Modern layout stable
    const auto before = toolBar->actions().size();
    QVERIFY(QMetaObject::invokeMethod(m_mainWindow.data(), "applySettingsChanges"));
    QCOMPARE(toolBar->actions().size(), before);

    // New entry is the primary (accent) button, with its label, also after an action change
    auto newEntry = m_mainWindow->findChild<QAction*>("actionEntryNew");
    QVERIFY(newEntry);
    auto newButton = qobject_cast<QToolButton*>(toolBar->widgetForAction(newEntry));
    QVERIFY(newButton);
    QCOMPARE(newButton->property("modernRole").toString(), QString("primary"));
    QCOMPARE(newButton->toolButtonStyle(), Qt::ToolButtonTextBesideIcon);
    newEntry->setEnabled(!newEntry->isEnabled());
    newEntry->setEnabled(!newEntry->isEnabled());
    QVERIFY(newButton->icon().cacheKey() != newEntry->icon().cacheKey());
}

void TestGuiModernUI::testAttachmentsReuseExistingWidget()
{
    selectEntry(QStringLiteral("Wi-Fi Home"));
    auto entry = m_dbWidget->currentSelectedEntry();
    QVERIFY(entry);
    QVERIFY(!m_dbWidget->findChild<QWidget*>("modernDetailsPanel")->findChild<EntryAttachmentsWidget*>());

    entry->attachments()->set(QStringLiteral("router-notes.txt"), QByteArrayLiteral("synthetic attachment"));
    QTRY_VERIFY(m_dbWidget->findChild<QWidget*>("modernDetailsPanel")->findChild<EntryAttachmentsWidget*>());
    auto attachments = m_dbWidget->findChild<QWidget*>("modernDetailsPanel")->findChild<EntryAttachmentsWidget*>();
    QVERIFY(attachments->isReadOnly());
}

void TestGuiModernUI::testColumnWidthsPersisted()
{
    auto view = m_dbWidget->findChild<QWidget*>("modernDatabaseView");
    auto splitter = view->findChild<QSplitter*>();
    QVERIFY(splitter);
    config()->remove(Config::GUI_ModernSplitterState);
    emit splitter->splitterMoved(300, 1);
    QVERIFY(!config()->get(Config::GUI_ModernSplitterState).toByteArray().isEmpty());
}

void TestGuiModernUI::testUnlockScreenStyled()
{
    QVERIFY(m_dbWidget->lock());
    QTRY_VERIFY(m_dbWidget->isLocked());
    auto unlock = m_dbWidget->findChild<QWidget*>("databaseOpenWidget");
    QVERIFY(unlock);
    QVERIFY(unlock->isVisible());
    QVERIFY(unlock->styleSheet().contains("#databaseOpenWidget"));

    const auto dir = qEnvironmentVariable("KPXC_MODERNUI_SCREENSHOT_DIR");
    if (!dir.isEmpty()) {
        QDir().mkpath(dir);
        m_mainWindow->resize(1280, 800);
        QTest::qWait(150);
        QVERIFY(m_mainWindow->grab().save(QDir(dir).absoluteFilePath(QStringLiteral("modern-unlock.png"))));
    }
}

void TestGuiModernUI::testSidebarHasNoDuplicates()
{
    auto sidebar = m_dbWidget->findChild<QWidget*>("modernSidebar");
    QVERIFY(sidebar);
    // Recycle Bin is reached through the groups tree only
    for (auto button : sidebar->findChildren<QPushButton*>()) {
        QVERIFY(button->text() != QStringLiteral("Recycle Bin"));
    }

    // "Clear Search" ("") and "All Entries" ("*") are hidden in the view; other searches and tags stay
    auto tagView = m_dbWidget->findChild<TagView*>("tagView");
    QVERIFY(tagView);
    auto model = tagView->model();
    int visible = 0;
    for (int row = 0; row < model->rowCount(); ++row) {
        const auto query = model->index(row, 0).data(Qt::UserRole).toString();
        const bool redundant = query.isEmpty() || query == QStringLiteral("*");
        QCOMPARE(tagView->isRowHidden(row), redundant);
        visible += redundant ? 0 : 1;
    }
    QVERIFY(visible > 0);

    // Still hidden after the model is rebuilt (lock/unlock replaces the database)
    QVERIFY(m_dbWidget->lock());
    QTRY_VERIFY(m_dbWidget->isLocked());
    m_mainWindow->openDatabase(m_dbFile.fileName(), QStringLiteral("a"));
    QTRY_VERIFY_WITH_TIMEOUT(!m_dbWidget->isLocked(), 15000);
    QApplication::processEvents();
    for (int row = 0; row < model->rowCount(); ++row) {
        const auto query = model->index(row, 0).data(Qt::UserRole).toString();
        QCOMPARE(tagView->isRowHidden(row), query.isEmpty() || query == QStringLiteral("*"));
    }
}

void TestGuiModernUI::testQuickCopyButtons()
{
    // A standalone delegate: verifies hit-testing and the request signal without touching the
    // developer's real clipboard (the panel routes requests to DatabaseWidget's copy slots).
    auto list = modernList();
    QVERIFY(list);
    ModernUI::EntryListDelegate delegate(m_dbWidget->entryView());
    QSignalSpy spy(&delegate, &ModernUI::EntryListDelegate::copyRequested);

    selectEntry(QStringLiteral("Git Hosting"));
    const auto index = list->currentIndex();
    QVERIFY(index.isValid());
    QStyleOptionViewItem option;
    option.rect = list->visualRect(index);
    QVERIFY(option.rect.width() > 200);

    // Rightmost button: password; the one to its left: username (entry has a username)
    const QPoint passwordPoint(option.rect.right() - 6 - 10 - 13 + 4, option.rect.center().y() + 1);
    const QPoint usernamePoint = passwordPoint - QPoint(28, 0);
    auto click = [&](const QPoint& point, QEvent::Type type) {
        QMouseEvent event(type, point, list->viewport()->mapToGlobal(point), Qt::LeftButton, Qt::LeftButton, {});
        return delegate.editorEvent(&event, list->model(), option, index);
    };

    QVERIFY(click(passwordPoint, QEvent::MouseButtonPress)); // swallowed: no selection/drag
    QCOMPARE(spy.count(), 0);
    QVERIFY(click(passwordPoint, QEvent::MouseButtonRelease));
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.last().at(1).value<ModernUI::EntryListDelegate::CopyField>(),
             ModernUI::EntryListDelegate::CopyField::Password);

    QVERIFY(click(usernamePoint, QEvent::MouseButtonRelease));
    QCOMPARE(spy.count(), 2);
    QCOMPARE(spy.last().at(1).value<ModernUI::EntryListDelegate::CopyField>(),
             ModernUI::EntryListDelegate::CopyField::Username);

    // Clicks on the text area are not handled by the copy buttons
    const QPoint textPoint(option.rect.left() + 80, option.rect.center().y());
    click(textPoint, QEvent::MouseButtonRelease);
    QCOMPARE(spy.count(), 2);
}

void TestGuiModernUI::testShortcutToolTips()
{
    selectEntry(QStringLiteral("Git Hosting"));
    auto details = m_dbWidget->findChild<QWidget*>("modernDetailsPanel");
    QVERIFY(details);
    auto copyPasswordAction = m_mainWindow->findChild<QAction*>("actionEntryCopyPassword");
    QVERIFY(copyPasswordAction);

    QAbstractButton* copyPassword = nullptr;
    for (auto button : details->findChildren<QAbstractButton*>()) {
        if (button->accessibleName() == QStringLiteral("Copy password")) {
            copyPassword = button;
        }
    }
    QVERIFY(copyPassword);
    QVERIFY(copyPassword->toolTip().startsWith(QStringLiteral("Copy password")));
    if (!copyPasswordAction->shortcut().isEmpty()) {
        QVERIFY(copyPassword->toolTip().contains(copyPasswordAction->shortcut().toString(QKeySequence::NativeText)));
    }
    // Never the secret itself
    auto entry = m_dbWidget->currentSelectedEntry();
    QVERIFY(entry);
    QVERIFY(!copyPassword->toolTip().contains(entry->password()));
}

void TestGuiModernUI::testModernEditorReplacesClassicEditor()
{
    selectEntry(QStringLiteral("Git Hosting"));
    auto entry = m_dbWidget->currentSelectedEntry();
    QVERIFY(entry);

    // The standard edit path (Edit button, menu, shortcut, double-click) lands in the Modern editor
    m_dbWidget->switchToEntryEdit();
    QApplication::processEvents();
    auto editor = m_dbWidget->findChild<ModernUI::EntryEditorPanel*>("modernEntryEditor");
    QVERIFY(editor);
    QTRY_VERIFY(editor->isVisible());
    QCOMPARE(editor->entry(), entry);
    QVERIFY(m_dbWidget->currentMode() == DatabaseWidget::Mode::ViewMode);

    // The hidden standard editor was cleared: no entry (and no password) left loaded in it
    auto classic = m_dbWidget->findChild<EditEntryWidget*>("editEntryWidget");
    QVERIFY(classic);
    QVERIFY(!classic->currentEntry());

    // Password masked in the editor
    auto password = editor->findChild<PasswordWidget*>("modernPasswordEdit");
    QVERIFY(password);
    QVERIFY(!password->isPasswordVisible());

    // Cancel without changes closes it and returns to the details
    QPointer<ModernUI::EntryEditorPanel> guard(editor);
    editor->cancel();
    QTRY_VERIFY(!guard);
}

void TestGuiModernUI::testModernEditorSavesWithHistory()
{
    selectEntry(QStringLiteral("Git Hosting"));
    auto entry = m_dbWidget->currentSelectedEntry();
    QVERIFY(entry);
    const int historyBefore = entry->historyItems().count();
    QVERIFY(!m_dbWidget->database()->isModified());

    m_dbWidget->switchToEntryEdit();
    QApplication::processEvents();
    auto editor = m_dbWidget->findChild<ModernUI::EntryEditorPanel*>("modernEntryEditor");
    QVERIFY(editor);
    auto title = editor->findChild<QLineEdit*>("modernTitleEdit");
    auto password = editor->findChild<PasswordWidget*>("modernPasswordEdit");
    QVERIFY(title && password);
    title->setText(QStringLiteral("Git Hosting (renamed)"));
    password->setText(QStringLiteral("synthetic-new-secret-42"));
    QVERIFY(editor->isModified());
    QVERIFY(editor->save());
    QApplication::processEvents();

    QCOMPARE(entry->title(), QStringLiteral("Git Hosting (renamed)"));
    QCOMPARE(entry->password(), QStringLiteral("synthetic-new-secret-42"));
    QCOMPARE(entry->historyItems().count(), historyBefore + 1);
    QVERIFY(m_dbWidget->database()->isModified());
    QCOMPARE(m_dbWidget->currentSelectedEntry(), entry);
}

void TestGuiModernUI::testModernEditorKeepsPasskey()
{
    // Synthetic passkey attributes (not a real credential): saving the entry in the editor must keep them
    selectEntry(QStringLiteral("Git Hosting"));
    auto entry = m_dbWidget->currentSelectedEntry();
    QVERIFY(entry);
    entry->attributes()->set(EntryAttributes::KPEX_PASSKEY_RELYING_PARTY, QStringLiteral("example.com"));
    entry->attributes()->set(EntryAttributes::KPEX_PASSKEY_PRIVATE_KEY_PEM, QStringLiteral("synthetic"), true);
    QVERIFY(entry->hasPasskey());

    m_dbWidget->switchToEntryEdit();
    QApplication::processEvents();
    auto editor = m_dbWidget->findChild<ModernUI::EntryEditorPanel*>("modernEntryEditor");
    QVERIFY(editor);
    editor->findChild<QLineEdit*>("modernTitleEdit")->setText(QStringLiteral("Git Hosting (passkey)"));
    QVERIFY(editor->save());
    QApplication::processEvents();
    QVERIFY(entry->hasPasskey());
    QCOMPARE(entry->attributes()->value(EntryAttributes::KPEX_PASSKEY_PRIVATE_KEY_PEM), QStringLiteral("synthetic"));
}

void TestGuiModernUI::testModernEditorCreatesEntry()
{
    m_dbWidget->endSearch();
    auto group = m_dbWidget->currentGroup();
    QVERIFY(group);
    const int before = group->entries().count();

    m_dbWidget->createEntry();
    QApplication::processEvents();
    auto editor = m_dbWidget->findChild<ModernUI::EntryEditorPanel*>("modernEntryEditor");
    QVERIFY(editor);
    QVERIFY(editor->isCreating());
    QCOMPARE(group->entries().count(), before); // nothing added until saved
    auto username = editor->findChild<QLineEdit*>("modernUsernameEdit");
    QVERIFY(username);
    QCOMPARE(username->text(), m_dbWidget->database()->metadata()->defaultUserName());

    editor->findChild<QLineEdit*>("modernTitleEdit")->setText(QStringLiteral("Synthetic New Entry"));
    username->setText(QStringLiteral("new.user@example.com"));
    QVERIFY(editor->save());
    QApplication::processEvents();

    QCOMPARE(group->entries().count(), before + 1);
    auto created = m_dbWidget->currentSelectedEntry();
    QVERIFY(created);
    QCOMPARE(created->title(), QStringLiteral("Synthetic New Entry"));
    QCOMPARE(created->username(), QStringLiteral("new.user@example.com"));
    QVERIFY(!created->uuid().isNull());
    QCOMPARE(created->group(), group);
}

void TestGuiModernUI::testModernEditorClosedOnLock()
{
    selectEntry(QStringLiteral("Git Hosting"));
    m_dbWidget->switchToEntryEdit();
    QApplication::processEvents();
    QPointer<ModernUI::EntryEditorPanel> editor =
        m_dbWidget->findChild<ModernUI::EntryEditorPanel*>("modernEntryEditor");
    QVERIFY(editor);
    editor->findChild<QLineEdit*>("modernTitleEdit")->setText(QStringLiteral("unsaved draft"));

    QVERIFY(m_dbWidget->lock());
    QTRY_VERIFY(m_dbWidget->isLocked());
    QTRY_VERIFY(!editor); // destroyed: no field buffers left
}

void TestGuiModernUI::testMoreOptionsOpensClassicEditor()
{
    selectEntry(QStringLiteral("Git Hosting"));
    auto entry = m_dbWidget->currentSelectedEntry();
    m_dbWidget->switchToEntryEdit();
    QApplication::processEvents();
    auto editor = m_dbWidget->findChild<ModernUI::EntryEditorPanel*>("modernEntryEditor");
    QVERIFY(editor);
    emit editor->moreOptionsRequested(entry);
    QApplication::processEvents();

    auto classic = m_dbWidget->findChild<EditEntryWidget*>("editEntryWidget");
    QTRY_VERIFY(classic->isVisible());
    QCOMPARE(classic->currentEntry(), entry);
    QVERIFY(classic->property("modernPage").toBool());
    QVERIFY(classic->styleSheet().contains(QStringLiteral("modernPage")));

    // Page tabs use the Modern rows, also after CategoryListWidget swaps its delegate on resize
    auto tabs = classic->findChild<QListWidget*>("categoryList");
    QVERIFY(tabs);
    QVERIFY(qobject_cast<ModernUI::CategoryListDelegate*>(tabs->itemDelegate()));
    m_mainWindow->resize(1100, 760);
    QApplication::processEvents();
    tabs->viewport()->grab(); // paints, which re-installs the Modern delegate
    QVERIFY(qobject_cast<ModernUI::CategoryListDelegate*>(tabs->itemDelegate()));
    QCOMPARE(tabs->visualRect(tabs->model()->index(0, 0)).height(), ModernUI::CategoryListDelegate::RowHeight);
    m_mainWindow->resize(1280, 800);
    QApplication::processEvents();

    for (const auto& name : {"editGroupWidget", "reportsDialog", "databaseSettingsDialog", "editEntryHistoryWidget"}) {
        auto page = m_dbWidget->findChild<QWidget*>(name);
        QVERIFY2(page && page->property("modernPage").toBool(), name);
    }

    classic->clear();
    QVERIFY(QMetaObject::invokeMethod(m_dbWidget.data(), "switchToMainView", Q_ARG(bool, false)));
    QTRY_VERIFY(m_dbWidget->findChild<QWidget*>("modernDatabaseView")->isVisible());
    // Back in view mode, editing goes to the Modern editor again
    m_dbWidget->switchToEntryEdit();
    QApplication::processEvents();
    QVERIFY(m_dbWidget->currentMode() == DatabaseWidget::Mode::ViewMode);
    auto again = m_dbWidget->findChild<ModernUI::EntryEditorPanel*>("modernEntryEditor");
    QVERIFY(again);
    again->cancel();
}

void TestGuiModernUI::testMessageWidgetStyled()
{
    m_dbWidget->showMessage(QStringLiteral("Synthetic warning"), MessageWidget::Warning, false, -1);
    QApplication::processEvents();
    bool found = false;
    for (auto widget : m_dbWidget->findChildren<KMessageWidget*>()) {
        if (!widget->isVisible()) {
            continue;
        }
        auto content = widget->findChild<QFrame*>(QString(), Qt::FindDirectChildrenOnly);
        QVERIFY(content);
        QVERIFY(content->styleSheet().startsWith(QStringLiteral("/* modernui */")));
        found = true;
    }
    QVERIFY(found);
    m_dbWidget->hideMessage();
}

namespace
{
    double relativeLuminance(const QColor& color)
    {
        auto channel = [](double c) { return c <= 0.03928 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4); };
        return 0.2126 * channel(color.redF()) + 0.7152 * channel(color.greenF()) + 0.0722 * channel(color.blueF());
    }

    double contrast(const QColor& a, const QColor& b)
    {
        const double la = relativeLuminance(a);
        const double lb = relativeLuminance(b);
        return (qMax(la, lb) + 0.05) / (qMin(la, lb) + 0.05);
    }
} // namespace

void TestGuiModernUI::testAppearancePersistsAndApplies()
{
    using namespace ModernUI;
    QSignalSpy changed(Appearance::notifier(), &AppearanceNotifier::changed);
    const int revision = Appearance::revision();

    auto appearance = Appearance::current();
    QCOMPARE(appearance.accent, QStringLiteral("emerald")); // default
    appearance.accent = QStringLiteral("blue");
    appearance.density = Density::Compact;
    appearance.corners = Corners::Round;
    appearance.avatarStyle = AvatarStyle::Icons;
    appearance.showSecondaryLine = false;
    appearance.save();

    QCOMPARE(changed.count(), 1);
    QVERIFY(Appearance::revision() > revision);
    QCOMPARE(config()->get(Config::GUI_ModernAccent).toString(), QStringLiteral("blue"));
    QCOMPARE(config()->get(Config::GUI_ModernDensity).toString(), QStringLiteral("compact"));
    QCOMPARE(config()->get(Config::GUI_ModernCorners).toString(), QStringLiteral("round"));
    QCOMPARE(config()->get(Config::GUI_ModernAvatarStyle).toString(), QStringLiteral("icons"));
    QCOMPARE(config()->get(Config::GUI_ModernShowSecondaryLine).toBool(), false);

    // Survives a reload from the stored config (simulated restart)
    Appearance::reload();
    QCOMPARE(Appearance::current().accent, QStringLiteral("blue"));
    QVERIFY(Appearance::current().density == Density::Compact);
    QVERIFY(Appearance::current().corners == Corners::Round);

    // Invalid stored values fall back to the defaults
    config()->set(Config::GUI_ModernAccent, QStringLiteral("no-such-color"));
    config()->set(Config::GUI_ModernDensity, QStringLiteral("huge"));
    Appearance::reload();
    QCOMPARE(Appearance::current().accent, QStringLiteral("emerald"));
    QVERIFY(Appearance::current().density == Density::Comfortable);

    // The accent reaches the theme and the style sheet
    config()->set(Config::GUI_ModernAccent, QStringLiteral("violet"));
    Appearance::reload();
    const auto theme = Theme::current();
    const auto& preset = Appearance::accentPreset(QStringLiteral("violet"));
    const QColor expected = theme.isDark() ? preset.dark : preset.light;
    QCOMPARE(theme.colors().accent, expected);
    QVERIFY(theme.styleSheet().contains(expected.name(), Qt::CaseInsensitive));

    // The Modern view restyles live
    auto modernView = m_dbWidget->findChild<QWidget*>("modernDatabaseView");
    QVERIFY(modernView);
    QVERIFY(modernView->styleSheet().contains(expected.name(), Qt::CaseInsensitive));
}

void TestGuiModernUI::testAccentContrast()
{
    using namespace ModernUI;
    for (const auto& preset : Appearance::accentPresets()) {
        auto appearance = Appearance::current();
        appearance.accent = preset.id;
        appearance.save();
        const auto colors = Theme::current().colors();
        // Text on accent buttons: WCAG AA for normal text
        QVERIFY2(contrast(colors.accent, colors.textOnAccent) >= 4.5, qPrintable(preset.id));
        // Accent-colored text (links, tags) on the content background
        QVERIFY2(contrast(colors.accent, colors.content) >= 4.5, qPrintable(preset.id));
    }
}

void TestGuiModernUI::testAppearanceDensityChangesRowHeight()
{
    using namespace ModernUI;
    m_dbWidget->search(QStringLiteral("*"));
    QApplication::processEvents();
    auto list = modernList();
    QVERIFY(list);
    QVERIFY(list->model()->rowCount() > 0);

    auto rowHeight = [list] {
        QApplication::processEvents();
        return list->visualRect(list->model()->index(0, list->modelColumn())).height();
    };
    const int comfortable = rowHeight();

    auto appearance = Appearance::current();
    appearance.density = Density::Compact;
    appearance.save();
    const int compact = rowHeight();
    QVERIFY2(compact < comfortable, qPrintable(QStringLiteral("%1 vs %2").arg(compact).arg(comfortable)));

    appearance.density = Density::Spacious;
    appearance.save();
    const int spacious = rowHeight();
    QVERIFY(spacious > comfortable);

    appearance.showSecondaryLine = false;
    appearance.save();
    QVERIFY(rowHeight() < spacious);

    // Sidebar rows follow the density too
    auto groupView = m_dbWidget->findChild<GroupView*>();
    QVERIFY(groupView);
    const auto groupIndex = groupView->model()->index(0, 0);
    appearance.density = Density::Compact;
    appearance.save();
    QApplication::processEvents();
    const int compactGroup = groupView->visualRect(groupIndex).height();
    appearance.density = Density::Spacious;
    appearance.save();
    QApplication::processEvents();
    QVERIFY(groupView->visualRect(groupIndex).height() > compactGroup);
}

void TestGuiModernUI::testCustomStyleSheet()
{
    using namespace ModernUI;
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    // Synthetic user theme; the mask delay must be stripped, tokens resolved
    const auto path = dir.filePath(QStringLiteral("mine.qss"));
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("QLabel#modernTestMarker { color: @accent@; }\n"
                   "QLineEdit { lineedit-password-mask-delay: 5000; border-width: 2px; }\n");
    }
    QString error;
    const auto loaded = Appearance::loadCustomStyleSheet(path, &error);
    QVERIFY(error.isEmpty());
    QVERIFY(loaded.contains(QStringLiteral("modernTestMarker")));
    QVERIFY(!loaded.contains(QStringLiteral("mask-delay")));
    QVERIFY(loaded.contains(QStringLiteral("border-width: 2px")));

    AppearanceDialog dialog(m_mainWindow.data());
    QVERIFY(dialog.setCustomStyleSheet(path));
    QCOMPARE(config()->get(Config::GUI_ModernCustomStyleSheet).toString(), QFileInfo(path).absoluteFilePath());
    const auto sheet = Theme::current().styleSheet();
    QVERIFY(sheet.contains(
        QStringLiteral("QLabel#modernTestMarker { color: %1; }").arg(Theme::current().colors().accent.name()),
        Qt::CaseInsensitive));
    QVERIFY(!sheet.contains(QStringLiteral("mask-delay")));
    // Appended after the Modern sheet, so user rules win
    QVERIFY(sheet.indexOf(QStringLiteral("modernTestMarker"))
            > sheet.indexOf(QStringLiteral("#modernAppearanceDialog")));
    auto modernView = m_dbWidget->findChild<QWidget*>("modernDatabaseView");
    QVERIFY(modernView->styleSheet().contains(QStringLiteral("modernTestMarker")));

    // Too large or missing files are rejected and leave the setting unchanged
    const auto big = dir.filePath(QStringLiteral("big.qss"));
    {
        QFile file(big);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QByteArray(Appearance::MaxCustomStyleSheetSize + 1, ' '));
    }
    QVERIFY(!dialog.setCustomStyleSheet(big));
    QVERIFY(!dialog.findChild<QLabel*>("modernStyleSheetError")->isHidden());
    QVERIFY(!dialog.setCustomStyleSheet(dir.filePath(QStringLiteral("missing.qss"))));
    QCOMPARE(config()->get(Config::GUI_ModernCustomStyleSheet).toString(), QFileInfo(path).absoluteFilePath());

    // Remove
    auto remove = dialog.findChild<QPushButton*>("modernRemoveStyleSheet");
    QVERIFY(remove && remove->isEnabled());
    remove->click();
    QVERIFY(config()->get(Config::GUI_ModernCustomStyleSheet).toString().isEmpty());
    QVERIFY(!Theme::current().styleSheet().contains(QStringLiteral("modernTestMarker")));
    QVERIFY(!remove->isEnabled());
}

void TestGuiModernUI::testAppearanceDialog()
{
    using namespace ModernUI;
    auto nav = m_dbWidget->findChild<QPushButton*>("modernAppearanceNav");
    QVERIFY(nav);
    QVERIFY(nav->isVisible());
    nav->click();
    QApplication::processEvents();
    QPointer<AppearanceDialog> dialog = m_mainWindow->findChild<AppearanceDialog*>("modernAppearanceDialog");
    QVERIFY(dialog);
    QTRY_VERIFY(dialog->isVisible());
    QVERIFY(dialog->windowModality() == Qt::WindowModal);
    QVERIFY(dialog->styleSheet().contains(QStringLiteral("segmented")));

    // Reflects the current settings
    QVERIFY(dialog->accentButton(QStringLiteral("emerald"))->isChecked());
    QCOMPARE(dialog->densityGroup()->checkedId(), static_cast<int>(Density::Comfortable));
    QVERIFY(dialog->secondaryLineCheck()->isChecked());

    // Every control saves immediately
    dialog->accentButton(QStringLiteral("indigo"))->click();
    QCOMPARE(config()->get(Config::GUI_ModernAccent).toString(), QStringLiteral("indigo"));
    dialog->densityGroup()->button(static_cast<int>(Density::Spacious))->click();
    QCOMPARE(config()->get(Config::GUI_ModernDensity).toString(), QStringLiteral("spacious"));
    dialog->cornersGroup()->button(static_cast<int>(Corners::Square))->click();
    QCOMPARE(config()->get(Config::GUI_ModernCorners).toString(), QStringLiteral("square"));
    dialog->avatarGroup()->button(static_cast<int>(AvatarStyle::Icons))->click();
    QCOMPARE(config()->get(Config::GUI_ModernAvatarStyle).toString(), QStringLiteral("icons"));
    dialog->secondaryLineCheck()->click();
    QCOMPARE(config()->get(Config::GUI_ModernShowSecondaryLine).toBool(), false);

    // Reset restores the defaults and the controls follow
    dialog->findChild<QPushButton*>("modernResetAppearance")->click();
    QCOMPARE(config()->get(Config::GUI_ModernAccent).toString(), QStringLiteral("emerald"));
    QCOMPARE(config()->get(Config::GUI_ModernDensity).toString(), QStringLiteral("comfortable"));
    QVERIFY(dialog->accentButton(QStringLiteral("emerald"))->isChecked());
    QCOMPARE(dialog->cornersGroup()->checkedId(), static_cast<int>(Corners::Default));
    QVERIFY(dialog->secondaryLineCheck()->isChecked());

    const auto shots = qEnvironmentVariable("KPXC_MODERNUI_SCREENSHOT_DIR");
    if (!shots.isEmpty()) {
        QDir().mkpath(shots);
        dialog->accentButton(QStringLiteral("blue"))->click();
        selectEntry(QStringLiteral("Git Hosting"));
        QTest::qWait(150);
        QVERIFY(dialog->grab().save(QDir(shots).absoluteFilePath(QStringLiteral("modern-appearance.png"))));
        QVERIFY(m_mainWindow->grab().save(QDir(shots).absoluteFilePath(QStringLiteral("modern-blue.png"))));
        dialog->accentButton(QStringLiteral("violet"))->click();
        dialog->densityGroup()->button(static_cast<int>(Density::Compact))->click();
        dialog->avatarGroup()->button(static_cast<int>(AvatarStyle::Icons))->click();
        QTest::qWait(150);
        QVERIFY(m_mainWindow->grab().save(QDir(shots).absoluteFilePath(QStringLiteral("modern-violet-compact.png"))));
    }

    dialog->findChild<QPushButton*>("modernAppearanceDone")->click();
    QTRY_VERIFY(!dialog); // deleted on close
}

void TestGuiModernUI::testPanelColors()
{
    using namespace ModernUI;
    const bool dark = kpxcApp->isDarkTheme();

    // Serialization: only known areas with "#rrggbb" values survive
    const auto parsed = Appearance::parseColors(QStringLiteral("sidebar=red;foo=#123456;list=#12345g;details=#ABCDEF"));
    QCOMPARE(parsed.size(), 1);
    QCOMPARE(parsed.value(ColorRole::Details), QColor(0xABCDEF));
    QCOMPARE(Appearance::serializeColors(parsed), QStringLiteral("details=#abcdef"));

    auto sidebar = m_dbWidget->findChild<QWidget*>("modernSidebar");
    auto list = m_dbWidget->findChild<QWidget*>("modernEntryListPanel");
    auto details = m_dbWidget->findChild<QWidget*>("modernDetailsStack");
    QVERIFY(sidebar && list && details);
    QVERIFY(sidebar->styleSheet().isEmpty()); // not customized: inherits the view's sheet

    // Awkward backgrounds: text, secondary text and accent must stay readable on each
    for (const QColor background : {QColor(0x1F2125), QColor(0x808080), QColor(0xFF0000), QColor(0xFFF8D6)}) {
        auto appearance = Appearance::current();
        appearance.setPanelColor(ColorRole::Sidebar, dark, background);
        appearance.save();
        const auto colors = Theme::forPanel(ColorRole::Sidebar).colors();
        const auto name = background.name();
        QCOMPARE(colors.sidebar, background);
        // AA everywhere (a mid grey cannot reach 7:1 with any text color)
        QVERIFY2(contrast(colors.textPrimary, background) >= 4.5, qPrintable(name));
        QVERIFY2(contrast(colors.textSecondary, background) >= 4.5, qPrintable(name));
        QVERIFY2(contrast(colors.textTertiary, background) >= 4.5, qPrintable(name));
        QVERIFY2(contrast(colors.accent, background) >= 4.5, qPrintable(name));
        QVERIFY2(contrast(colors.accent, colors.textOnAccent) >= 4.5, qPrintable(name));
        QVERIFY(sidebar->styleSheet().contains(name, Qt::CaseInsensitive));
    }
    // Other areas are untouched; stored in the current mode only
    QVERIFY(list->styleSheet().isEmpty());
    QVERIFY(!config()->get(dark ? Config::GUI_ModernColorsDark : Config::GUI_ModernColorsLight).toString().isEmpty());
    QVERIFY(config()->get(dark ? Config::GUI_ModernColorsLight : Config::GUI_ModernColorsDark).toString().isEmpty());

    // Cards: text follows the card color, inside the details panel's sheet
    const QColor card = dark ? QColor(0xF4F1EA) : QColor(0x23262B);
    auto appearance = Appearance::current();
    appearance.setPanelColor(ColorRole::Cards, dark, card);
    appearance.save();
    const auto detailsColors = Theme::forPanel(ColorRole::Details).colors();
    QCOMPARE(detailsColors.surface, card);
    QVERIFY(contrast(detailsColors.cardText, card) >= 7.0);
    QVERIFY(contrast(detailsColors.cardTextSecondary, card) >= 4.5);
    QVERIFY(details->styleSheet().contains(card.name(), Qt::CaseInsensitive));
    QVERIFY(details->styleSheet().contains(detailsColors.cardText.name(), Qt::CaseInsensitive));

    // Clearing restores inheritance
    appearance = Appearance::current();
    appearance.setPanelColor(ColorRole::Sidebar, dark, {});
    appearance.setPanelColor(ColorRole::Cards, dark, {});
    appearance.save();
    QVERIFY(sidebar->styleSheet().isEmpty());
    QVERIFY(details->styleSheet().isEmpty());
}

void TestGuiModernUI::testPaletteAndCustomAccent()
{
    using namespace ModernUI;
    // Start from a resolved theme: the test process may not have applied "auto" for the current system look
    kpxcApp->applyTheme();
    QApplication::processEvents();
    const bool dark = kpxcApp->isDarkTheme();
    AppearanceDialog dialog(m_mainWindow.data());
    QVERIFY(dialog.paletteButton(QStringLiteral("default"))->isChecked());
    QCOMPARE(dialog.editsDarkColors(), dark);

    dialog.paletteButton(QStringLiteral("sand"))->click();
    QCOMPARE(Appearance::current().matchingPalette(), QStringLiteral("sand"));
    QVERIFY(!config()->get(Config::GUI_ModernColorsLight).toString().isEmpty());
    QVERIFY(!config()->get(Config::GUI_ModernColorsDark).toString().isEmpty());
    QVERIFY(dialog.paletteButton(QStringLiteral("sand"))->isChecked());
    QVERIFY(!dialog.paletteButton(QStringLiteral("default"))->isChecked());
    QVERIFY(dialog.colorResetButton(ColorRole::Sidebar)->isEnabled());

    // Changing one area makes it a custom mix; reset of that area works from the panel
    dialog.setPanelColor(ColorRole::List, QColor(0x334455));
    QVERIFY(Appearance::current().matchingPalette().isEmpty());
    QVERIFY(!dialog.paletteButton(QStringLiteral("sand"))->isChecked());
    QCOMPARE(dialog.colorButton(ColorRole::List)->text(), QStringLiteral("#334455"));
    dialog.colorResetButton(ColorRole::List)->click();
    QVERIFY(!Appearance::current().panelColor(ColorRole::List, dark).isValid());

    // Choosing the other mode in the Colors tab previews it: the window switches, the user's theme
    // setting comes back when the panel closes, and edits go to the mode on screen
    const auto userTheme = config()->get(Config::GUI_ApplicationTheme).toString();
    auto modernView = m_dbWidget->findChild<QWidget*>("modernDatabaseView");
    dialog.editModeGroup()->button(dark ? 0 : 1)->click();
    QVERIFY(dialog.isPreviewingMode());
    QCOMPARE(kpxcApp->isDarkTheme(), !dark);
    QCOMPARE(dialog.editsDarkColors(), !dark);
    QApplication::processEvents(); // the view restyles on the deferred palette change
    const auto previewContent = (dark ? Theme::light() : Theme::dark()).colors().content.name();
    QVERIFY(modernView->styleSheet().contains(previewContent));
    dialog.setPanelColor(ColorRole::Details, QColor(0x445566));
    QCOMPARE(Appearance::current().panelColor(ColorRole::Details, !dark), QColor(0x445566));
    QVERIFY(Appearance::current().panelColor(ColorRole::Details, dark) != QColor(0x445566));
    // Back to the original mode ends the preview
    dialog.editModeGroup()->button(dark ? 1 : 0)->click();
    QVERIFY(!dialog.isPreviewingMode());
    QCOMPARE(config()->get(Config::GUI_ApplicationTheme).toString(), userTheme);
    QCOMPARE(kpxcApp->isDarkTheme(), dark);
    // Closing while previewing restores the user's setting too
    dialog.editModeGroup()->button(dark ? 0 : 1)->click();
    QCOMPARE(kpxcApp->isDarkTheme(), !dark);
    dialog.reject();
    QVERIFY(!dialog.isPreviewingMode());
    QCOMPARE(config()->get(Config::GUI_ApplicationTheme).toString(), userTheme);
    QCOMPARE(kpxcApp->isDarkTheme(), dark);

    // General tab: permanent mode, through the View > Theme actions (menu stays in sync)
    auto lightAction = m_mainWindow->findChild<QAction*>("actionThemeLight");
    QVERIFY(lightAction);
    dialog.modeGroup()->button(1)->click();
    QCOMPARE(config()->get(Config::GUI_ApplicationTheme).toString(), QStringLiteral("light"));
    QVERIFY(!kpxcApp->isDarkTheme());
    QVERIFY(lightAction->isChecked());
    dialog.modeGroup()->button(2)->click();
    QCOMPARE(config()->get(Config::GUI_ApplicationTheme).toString(), QStringLiteral("dark"));
    QVERIFY(kpxcApp->isDarkTheme());
    config()->set(Config::GUI_ApplicationTheme, userTheme);
    kpxcApp->applyTheme();
    QApplication::processEvents();

    dialog.paletteButton(QStringLiteral("default"))->click();
    QVERIFY(config()->get(Config::GUI_ModernColorsLight).toString().isEmpty());
    QVERIFY(config()->get(Config::GUI_ModernColorsDark).toString().isEmpty());

    // Custom accent: any color, kept readable
    dialog.setCustomAccent(QColor(0xFFEE00));
    QCOMPARE(config()->get(Config::GUI_ModernAccent).toString(), QStringLiteral("#ffee00"));
    QVERIFY(dialog.customAccentButton()->isChecked());
    const auto colors = Theme::current().colors();
    QVERIFY(contrast(colors.accent, colors.content) >= 4.5);
    QVERIFY(contrast(colors.accent, colors.textOnAccent) >= 4.5);
    Appearance::reload();
    QCOMPARE(Appearance::current().accent, QStringLiteral("#ffee00"));

    dialog.resetToDefaults();
    QCOMPARE(config()->get(Config::GUI_ModernAccent).toString(), QStringLiteral("emerald"));
    QVERIFY(dialog.accentButton(QStringLiteral("emerald"))->isChecked());

    const auto shots = qEnvironmentVariable("KPXC_MODERNUI_SCREENSHOT_DIR");
    if (!shots.isEmpty()) {
        QDir().mkpath(shots);
        for (const auto& theme : {QStringLiteral("light"), QStringLiteral("dark")}) {
            config()->set(Config::GUI_ApplicationTheme, theme);
            kpxcApp->applyTheme();
            QApplication::processEvents();
            selectEntry(QStringLiteral("Git Hosting"));
            for (const auto& palette : {QStringLiteral("contrast"), QStringLiteral("sand"), QStringLiteral("mist")}) {
                dialog.paletteButton(palette)->click();
                QTest::qWait(150);
                QVERIFY(m_mainWindow->grab().save(
                    QDir(shots).absoluteFilePath(QStringLiteral("modern-palette-%1-%2.png").arg(palette, theme))));
            }
        }
        dialog.editModeGroup()->button(1)->click();
        dialog.showPage(AppearanceDialog::Page::Colors);
        dialog.show();
        QTest::qWait(150);
        QVERIFY(dialog.grab().save(QDir(shots).absoluteFilePath(QStringLiteral("modern-appearance-colors.png"))));
        dialog.hide();
    }
}

void TestGuiModernUI::testSwitchesBetweenLightAndDark()
{
    using namespace ModernUI;
    auto modernView = m_dbWidget->findChild<QWidget*>("modernDatabaseView");
    auto toolBar = m_mainWindow->findChild<QToolBar*>("toolBar");
    QVERIFY(modernView && toolBar);
    const auto lightContent = Theme::light().colors().content.name();
    const auto darkContent = Theme::dark().colors().content.name();
    for (const auto& theme :
         {QStringLiteral("dark"), QStringLiteral("light"), QStringLiteral("dark"), QStringLiteral("light")}) {
        config()->set(Config::GUI_ApplicationTheme, theme);
        kpxcApp->applyTheme();
        QApplication::processEvents();
        QApplication::processEvents();
        const bool dark = theme == QLatin1String("dark");
        QCOMPARE(kpxcApp->isDarkTheme(), dark);
        QCOMPARE(Theme::current().isDark(), dark);
        const auto expected = dark ? darkContent : lightContent;
        QVERIFY2(modernView->styleSheet().contains(QStringLiteral("#modernDatabaseView, #modernDatabaseView QSplitter, "
                                                                  "#modernDetailsStack {\n    background-color: %1")
                                                       .arg(expected)),
                 qPrintable(theme));
        QCOMPARE(m_mainWindow->centralWidget()->palette().color(QPalette::Window).name(), expected);
        // Re-applying the same theme (as a system appearance change does) must not bring back an old canvas
        kpxcApp->applyTheme();
        QApplication::processEvents();
        QApplication::processEvents();
        QCOMPARE(m_mainWindow->centralWidget()->palette().color(QPalette::Window).name(), expected);
        QVERIFY2(toolBar->styleSheet().contains(
                     QStringLiteral("QToolBar[modernChrome=\"true\"] {\n    background-color: %1").arg(expected)),
                 qPrintable(theme));
    }
}

void TestGuiModernUI::testModernEditorTabs()
{
    // ---- Custom fields: edit, add, protect; validation; TOTP attributes preserved
    selectEntry(QStringLiteral("Git Hosting"));
    auto entry = m_dbWidget->currentSelectedEntry();
    QVERIFY(entry && entry->hasTotp());
    const auto otp = entry->attributes()->value(Totp::ATTRIBUTE_OTP);
    const int historyBefore = entry->historyItems().size();
    m_dbWidget->switchToEntryEdit();
    QApplication::processEvents();
    auto editor = m_dbWidget->findChild<ModernUI::EntryEditorPanel*>("modernEntryEditor");
    QVERIFY(editor);
    QVERIFY(editor->currentPage() == ModernUI::EntryEditorPanel::Page::General);

    auto fieldsTab = editor->findChild<QPushButton*>("modernEditorTab_1");
    QVERIFY(fieldsTab);
    QVERIFY(fieldsTab->text().endsWith(QStringLiteral("2"))); // Recovery code, Team (not the TOTP keys)
    fieldsTab->click();
    QVERIFY(editor->currentPage() == ModernUI::EntryEditorPanel::Page::Fields);

    auto names = editor->findChildren<QLineEdit*>("modernCustomFieldName");
    auto values = editor->findChildren<QLineEdit*>("modernCustomFieldValue");
    QCOMPARE(names.size(), 2);
    for (int i = 0; i < names.size(); ++i) {
        QVERIFY(names.at(i)->text() != Totp::ATTRIBUTE_OTP);
        // Protected values are masked until revealed
        const bool isProtected = entry->attributes()->isProtected(names.at(i)->text());
        QCOMPARE(values.at(i)->echoMode() == QLineEdit::Password, isProtected);
        QVERIFY(values.at(i)->toolTip().isEmpty());
    }

    // A duplicate name is rejected and nothing is written
    editor->addField(QStringLiteral("Team"), QStringLiteral("Other"));
    QVERIFY(!editor->save());
    QVERIFY(editor->isVisible());
    QCOMPARE(entry->attributes()->value(QStringLiteral("Team")), QStringLiteral("Platform"));
    auto rows = editor->findChildren<QLineEdit*>("modernCustomFieldName");
    rows.last()->setText(QStringLiteral("Account PIN"));
    // Protect the new field
    auto protectButtons = editor->findChildren<QToolButton*>();
    QToolButton* lastProtect = nullptr;
    for (auto button : protectButtons) {
        if (button->accessibleName() == QStringLiteral("Protect value")) {
            lastProtect = button;
        }
    }
    QVERIFY(lastProtect);
    lastProtect->setChecked(true);
    QVERIFY(editor->save());
    QApplication::processEvents();

    QCOMPARE(entry->attributes()->value(QStringLiteral("Account PIN")), QStringLiteral("Other"));
    QVERIFY(entry->attributes()->isProtected(QStringLiteral("Account PIN")));
    QCOMPARE(entry->attributes()->value(QStringLiteral("Team")), QStringLiteral("Platform"));
    QCOMPARE(entry->attributes()->value(Totp::ATTRIBUTE_OTP), otp); // preserved
    QVERIFY(entry->hasTotp());
    QCOMPARE(entry->historyItems().size(), historyBefore + 1);

    // ---- Removing a field
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete); // the previous editor
    m_dbWidget->switchToEntryEdit();
    QApplication::processEvents();
    editor = m_dbWidget->findChild<ModernUI::EntryEditorPanel*>("modernEntryEditor");
    QVERIFY(editor);
    editor->showPage(ModernUI::EntryEditorPanel::Page::Fields);
    for (auto row : editor->findChildren<QWidget*>("modernCustomField")) {
        if (row->findChild<QLineEdit*>("modernCustomFieldName")->text() == QStringLiteral("Account PIN")) {
            for (auto button : row->findChildren<QToolButton*>()) {
                if (button->accessibleName() == QStringLiteral("Remove field")) {
                    button->click();
                }
            }
        }
    }
    QApplication::processEvents();
    QVERIFY(editor->isModified());
    QVERIFY(editor->save());
    QVERIFY(!entry->attributes()->hasKey(QStringLiteral("Account PIN")));

    // ---- Attachments and icon pages reuse the standard editor's widgets
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete); // the previous editor
    m_dbWidget->switchToEntryEdit();
    QApplication::processEvents();
    editor = m_dbWidget->findChild<ModernUI::EntryEditorPanel*>("modernEntryEditor");
    QVERIFY(editor);
    editor->showPage(ModernUI::EntryEditorPanel::Page::Attachments);
    auto attachments = editor->findChild<EntryAttachmentsWidget*>();
    QVERIFY(attachments);
    QTRY_VERIFY(attachments->isVisible());
    QVERIFY(!attachments->isReadOnly());
    editor->showPage(ModernUI::EntryEditorPanel::Page::Icon);
    QTRY_VERIFY(editor->findChild<EditWidgetIcons*>()->isVisible());
    QVERIFY(!editor->isModified());
    editor->cancel();
    QApplication::processEvents();
}

void TestGuiModernUI::testPasswordGeneratorStyled()
{
    // Main window page: Modern card, options untouched
    auto page = m_mainWindow->findChild<PasswordGeneratorWidget*>("passwordGeneratorWidget");
    QVERIFY(page);
    QVERIFY(page->property("modernPage").toBool());
    QVERIFY(page->property("modernCard").toBool());
    QVERIFY(page->styleSheet().contains(QStringLiteral("PasswordGeneratorWidget")));

    // Popup from the Modern editor's password field
    selectEntry(QStringLiteral("Forum"));
    m_dbWidget->switchToEntryEdit();
    QApplication::processEvents();
    auto editor = m_dbWidget->findChild<ModernUI::EntryEditorPanel*>("modernEntryEditor");
    QVERIFY(editor);
    auto passwordWidget = editor->findChild<PasswordWidget*>("modernPasswordEdit");
    QVERIFY(passwordWidget);
    QVERIFY(QMetaObject::invokeMethod(passwordWidget, "popupPasswordGenerator"));
    QApplication::processEvents();
    auto popup = passwordWidget->findChild<PasswordGeneratorWidget*>();
    QVERIFY(popup);
    QTRY_VERIFY(popup->property("modernPage").toBool());
    QVERIFY(!popup->property("modernCard").toBool());
    popup->close();
    QApplication::processEvents();
    editor->cancel();
    QApplication::processEvents();
}

void TestGuiModernUI::testCopyToast()
{
    // Drives the toast through Clipboard's own countdown signal, so the real clipboard is never touched.
    auto toast = m_dbWidget->findChild<ModernUI::CopyToast*>("modernCopyToast");
    QVERIFY(toast);
    QVERIFY(!toast->isVisible());

    // A clear signal with no toast showing is ignored
    emit clipboard() -> updateCountdown(-1, QString());
    QVERIFY(!toast->isVisible());

    selectEntry(QStringLiteral("Git Hosting"));
    const QString status = QStringLiteral("Clearing the clipboard in 10 second(s)…");
    emit clipboard() -> updateCountdown(100, status);
    QApplication::processEvents();
    QVERIFY(toast->isVisible());
    QVERIFY(toast->isShowing());
    QCOMPARE(toast->title(), QStringLiteral("Copied to clipboard"));
    QCOMPARE(toast->message(), status);
    QCOMPARE(toast->progress(), 1.0);
    QVERIFY(toast->clearButton()->isVisible());

    // Centered at the bottom of the Modern view
    auto view = toast->parentWidget();
    QTRY_VERIFY(qAbs(toast->geometry().center().x() - view->width() / 2) <= 1);
    QTRY_VERIFY(toast->geometry().bottom() < view->height() && toast->geometry().bottom() > view->height() - 60);

    // The countdown drains smoothly towards the reported value
    emit clipboard() -> updateCountdown(50, QStringLiteral("Clearing the clipboard in 5 second(s)…"));
    QTRY_COMPARE(toast->progress(), 0.5);

    // No secret ever reaches the toast: only Clipboard's status text is shown
    auto entry = m_dbWidget->currentSelectedEntry();
    QVERIFY(entry);
    for (auto label : toast->findChildren<QLabel*>()) {
        QVERIFY(!label->text().contains(entry->password()));
        QVERIFY(!label->text().contains(entry->username()));
    }

    // "Clear now" uses the existing slot; with nothing copied by this test it only ends the countdown
    QSignalSpy cleared(clipboard(), &Clipboard::updateCountdown);
    toast->clearButton()->click();
    QCOMPARE(cleared.count(), 1);
    QCOMPARE(cleared.first().at(0).toInt(), -1);
    QCOMPARE(toast->title(), QStringLiteral("Clipboard cleared"));
    QVERIFY(!toast->clearButton()->isVisible());
    QTRY_VERIFY_WITH_TIMEOUT(!toast->isVisible(), 4000);
}

void TestGuiModernUI::testTotpRing()
{
    // Hide the code (upstream preference) to check that the countdown alone stays visible
    config()->set(Config::Security_HideTotpPreviewPanel, true);
    selectEntry(QStringLiteral("Git Hosting"));
    QApplication::processEvents();
    auto details = m_dbWidget->findChild<QWidget*>("modernDetailsPanel");
    QVERIFY(details);
    auto ring = details->findChild<ModernUI::TotpRing*>("modernTotpRing");
    QVERIFY(ring);
    QVERIFY(ring->isVisible());

    // The code stays hidden, but the countdown (not secret) is shown
    auto totpRow = ring->parentWidget();
    while (totpRow && !qobject_cast<ModernUI::FieldRow*>(totpRow)) {
        totpRow = totpRow->parentWidget();
    }
    QVERIFY(totpRow);
    QVERIFY(!static_cast<ModernUI::FieldRow*>(totpRow)->isRevealed());

    const int seconds = ring->remainingSeconds();
    QVERIFY(seconds >= 1 && seconds <= 30);
    QVERIFY(ring->remainingFraction() > 0.0 && ring->remainingFraction() <= 1.0);
    QCOMPARE(ring->isWarning(), seconds <= ModernUI::TotpRing::WarningSeconds);

    bool secondsShown = false;
    for (auto label : totpRow->findChildren<QLabel*>()) {
        if (label->text().endsWith(QStringLiteral(" s")) && label->isVisible()) {
            secondsShown = true;
        }
    }
    QVERIFY(secondsShown);
    QVERIFY(!ring->accessibleName().isEmpty());

    // Entries without TOTP have no ring
    selectEntry(QStringLiteral("Forum"));
    QVERIFY(!details->findChild<ModernUI::TotpRing*>("modernTotpRing"));
}

void TestGuiModernUI::testEmptyStateActions()
{
    auto list = modernList();
    QVERIFY(list);
    auto panel = m_dbWidget->findChild<QWidget*>("modernEntryListPanel");
    QVERIFY(panel);

    // No search results: "Clear search" ends the search
    m_dbWidget->search(QStringLiteral("no-such-entry-zzzz"));
    QApplication::processEvents();
    QPushButton* action = nullptr;
    for (auto button : panel->findChildren<QPushButton*>()) {
        if (button->text() == QStringLiteral("Clear search")) {
            action = button;
        }
    }
    QVERIFY(action);
    QTRY_VERIFY(action->isVisible());
    action->click();
    QApplication::processEvents();
    QVERIFY(!m_dbWidget->isSearchActive());

    // Empty group: "New Entry" goes through the existing action and opens the Modern editor
    auto group = new Group();
    group->setUuid(QUuid::createUuid());
    group->setName(QStringLiteral("Empty"));
    group->setParent(m_dbWidget->database()->rootGroup());
    m_dbWidget->groupView()->setCurrentGroup(group);
    QApplication::processEvents();
    QTRY_VERIFY(!list->isVisible());
    action = nullptr;
    for (auto button : panel->findChildren<QPushButton*>()) {
        if (button->text() == QStringLiteral("New Entry") && button->isVisible()) {
            action = button;
        }
    }
    QVERIFY(action);
    QVERIFY(action->isEnabled());
    action->click();
    QApplication::processEvents();
    auto editor = m_dbWidget->findChild<ModernUI::EntryEditorPanel*>("modernEntryEditor");
    QTRY_VERIFY(editor && editor->isVisible());
    QVERIFY(editor->isCreating());
    editor->cancel();
    QApplication::processEvents();
}

void TestGuiModernUI::testScreenshots()
{
    const auto dir = qEnvironmentVariable("KPXC_MODERNUI_SCREENSHOT_DIR");
    if (dir.isEmpty()) {
        QSKIP("Set KPXC_MODERNUI_SCREENSHOT_DIR to render screenshots");
    }
    QDir().mkpath(dir);

    for (const auto& theme : {QStringLiteral("light"), QStringLiteral("dark")}) {
        config()->set(Config::GUI_ApplicationTheme, theme);
        kpxcApp->applyTheme();
        QApplication::processEvents();

        m_mainWindow->resize(1280, 800);
        m_dbWidget->endSearch();
        selectEntry(QStringLiteral("Git Hosting"));
        QApplication::processEvents();
        QTest::qWait(150);
        QVERIFY(m_mainWindow->grab().save(QDir(dir).absoluteFilePath(QStringLiteral("modern-%1.png").arg(theme))));

        // Copy notice (driven by Clipboard's countdown signal; the real clipboard is not touched)
        emit clipboard() -> updateCountdown(70, QStringLiteral("Clearing the clipboard in 7 seconds…"));
        QTest::qWait(400);
        QVERIFY(
            m_mainWindow->grab().save(QDir(dir).absoluteFilePath(QStringLiteral("modern-toast-%1.png").arg(theme))));
        if (auto toast = m_dbWidget->findChild<ModernUI::CopyToast*>("modernCopyToast")) {
            toast->hide();
        }

        // Empty state with its call to action
        m_dbWidget->search(QStringLiteral("no-such-entry-zzzz"));
        QTest::qWait(150);
        QVERIFY(
            m_mainWindow->grab().save(QDir(dir).absoluteFilePath(QStringLiteral("modern-empty-%1.png").arg(theme))));
        m_dbWidget->endSearch();
        selectEntry(QStringLiteral("Git Hosting"));
        QTest::qWait(100);

        m_dbWidget->switchToEntryEdit();
        QApplication::processEvents();
        QTest::qWait(150);
        QVERIFY(
            m_mainWindow->grab().save(QDir(dir).absoluteFilePath(QStringLiteral("modern-editor-%1.png").arg(theme))));
        // Generator popup opened from the Modern editor's password field
        if (auto editor = m_dbWidget->findChild<ModernUI::EntryEditorPanel*>("modernEntryEditor")) {
            auto passwordWidget = editor->findChild<PasswordWidget*>("modernPasswordEdit");
            QVERIFY(passwordWidget);
            QVERIFY(QMetaObject::invokeMethod(passwordWidget, "popupPasswordGenerator"));
            QApplication::processEvents();
            auto popup = passwordWidget->findChild<PasswordGeneratorWidget*>();
            QVERIFY(popup);
            QTRY_VERIFY(popup->property("modernPage").toBool());
            QTest::qWait(150);
            QVERIFY(popup->grab().save(
                QDir(dir).absoluteFilePath(QStringLiteral("modern-generator-popup-%1.png").arg(theme))));
            popup->close();
            QApplication::processEvents();
        }

        // Editor tabs: custom fields and icon
        if (auto editor = m_dbWidget->findChild<ModernUI::EntryEditorPanel*>("modernEntryEditor")) {
            editor->showPage(ModernUI::EntryEditorPanel::Page::Fields);
            QTest::qWait(100);
            QVERIFY(m_mainWindow->grab().save(
                QDir(dir).absoluteFilePath(QStringLiteral("modern-editor-fields-%1.png").arg(theme))));
            editor->showPage(ModernUI::EntryEditorPanel::Page::Icon);
            QTest::qWait(100);
            QVERIFY(m_mainWindow->grab().save(
                QDir(dir).absoluteFilePath(QStringLiteral("modern-editor-icon-%1.png").arg(theme))));
            editor->showPage(ModernUI::EntryEditorPanel::Page::General);
        }

        // Full upstream editor ("More options…"), restyled
        if (auto editor = m_dbWidget->findChild<ModernUI::EntryEditorPanel*>("modernEntryEditor")) {
            emit editor->moreOptionsRequested(m_dbWidget->currentSelectedEntry());
        }
        QApplication::processEvents();
        QTest::qWait(150);
        QVERIFY(m_mainWindow->grab().save(
            QDir(dir).absoluteFilePath(QStringLiteral("modern-fulleditor-%1.png").arg(theme))));
        if (auto classic = m_dbWidget->findChild<EditEntryWidget*>("editEntryWidget")) {
            if (auto tabs = classic->findChild<QListWidget*>("categoryList")) {
                tabs->setCurrentRow(1); // Advanced
                QTest::qWait(150);
                QVERIFY(m_mainWindow->grab().save(
                    QDir(dir).absoluteFilePath(QStringLiteral("modern-fulleditor-advanced-%1.png").arg(theme))));
                tabs->setCurrentRow(0);
            }
        }
        if (auto classic = m_dbWidget->findChild<EditEntryWidget*>("editEntryWidget")) {
            classic->clear();
        }
        QVERIFY(QMetaObject::invokeMethod(m_dbWidget.data(), "switchToMainView", Q_ARG(bool, false)));
        QApplication::processEvents();

        // Password generator page
        auto generatorAction = m_mainWindow->findChild<QAction*>("actionPasswordGenerator");
        QVERIFY(generatorAction);
        generatorAction->trigger();
        QTest::qWait(200);
        QVERIFY(m_mainWindow->grab().save(
            QDir(dir).absoluteFilePath(QStringLiteral("modern-generator-%1.png").arg(theme))));
        generatorAction->trigger();
        QApplication::processEvents();
    }
}

int main(int argc, char* argv[])
{
    Application app(argc, argv);
    app.setApplicationName("KeePassXC");
    app.setApplicationVersion(KEEPASSXC_VERSION);
    app.setQuitOnLastWindowClosed(false);
    app.applyTheme();
    TestGuiModernUI tc;
    QTEST_SET_MAIN_SOURCE_PATH
    return QTest::qExec(&tc, argc, argv);
}

#include "TestGuiModernUI.moc"
