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

// Modern UI (fork addition): tests of the Modern UI (Qt Quick). Built only with KPXC_FEATURE_MODERNUI (default).

#include <QAccessible>
#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QItemSelectionModel>
#include <QJSValue>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMenu>
#include <QMessageBox>
#include <QMetaMethod>
#include <QMetaProperty>
#include <QPointer>
#include <QPushButton>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickPaintedItem>
#include <QQuickWidget>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QSplitter>
#include <QStackedWidget>
#include <QTabBar>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QToolBar>
#include <functional>

#include "browser/BrowserService.h"
#include "browser/BrowserSettings.h"
#include "config-keepassx-tests.h"
#include "core/Config.h"
#include "core/DatabaseStats.h"
#include "core/Entry.h"
#include "core/EntryAttachments.h"
#include "core/EntryAttributes.h"
#include "core/Group.h"
#include "core/Metadata.h"
#include "core/Tools.h"
#include "core/Totp.h"
#include "crypto/Crypto.h"
#include "crypto/kdf/Argon2Kdf.h"
#include "format/KeePass2.h"
#include "gui-modernui/InterfaceMode.h"
#include "gui-modernui/quick/QuickBridge.h"
#include "gui-modernui/quick/QuickDatabaseStyle.h"
#include "gui-modernui/quick/QuickDatabaseView.h"
#include "gui-modernui/quick/QuickEntryEditor.h"
#include "gui-modernui/quick/QuickGroupEditor.h"
#include "gui-modernui/quick/QuickInputGuard.h"
#include "gui-modernui/quick/QuickMessageBox.h"
#include "gui-modernui/quick/QuickNewDatabase.h"
#include "gui-modernui/quick/QuickPanel.h"
#include "gui-modernui/quick/QuickStartScreen.h"
#include "gui-modernui/quick/QuickTheme.h"
#include "gui-modernui/quick/QuickThemeEditor.h"
#include "gui-modernui/quick/QuickTopBar.h"
#include "gui-modernui/quick/SecretInput.h"
#include "gui-modernui/quick/SecretText.h"
#include "gui-modernui/theme/Appearance.h"
#include "gui-modernui/theme/Theme.h"
#include "gui-modernui/views/DatabaseView.h"
#include "gui/ActionCollection.h"
#include "gui/Application.h"
#include "gui/Clipboard.h"
#include "gui/DatabaseTabWidget.h"
#include "gui/DatabaseWidget.h"
#include "gui/Icons.h"
#include "gui/MainWindow.h"
#include "gui/MessageBox.h"
#include "gui/PasswordWidget.h"
#include "gui/SearchWidget.h"
#include "gui/entry/EntryView.h"
#include "gui/group/GroupModel.h"
#include "gui/group/GroupView.h"
#include "gui/osutils/OSUtils.h"
#include "gui/wizard/NewDatabaseWizard.h"
#include "keeshare/KeeShare.h"
#include "keys/CompositeKey.h"
#include "keys/FileKey.h"
#include "keys/PasswordKey.h"
#include "sshagent/KeeAgentSettings.h"
#include "util/TemporaryFile.h"

using ModernUI::Appearance;
using ModernUI::ColorRole;
using ModernUI::QuickBridge;

class TestGuiModernUI : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void cleanupTestCase();

    void testQuickViewInstalled();
    void testSelectionIsShared();
    void testClickSelectsEntry();
    void testGroupSelectionIsShared();
    void testSecretsNeverExposedToQml();
    void testSecretTextMasksByDefault();
    void testCopyToast();
    void testLockClearsDetails();
    void testThemeFollowsApplicationTheme();
    void testEditorOpensForEditAndNew();
    void testEditorSave();
    void testEditorMultilineFields();
    void testEditorCreatesEntry();
    void testEditorValidation();
    void testEditorSecretsOnlyInInputs();
    void testEditorClosesOnLock();
    void testDatabaseTextIsPlainText();
    void testSceneIsOffline();
    void testEntryModelIsClosed();
    void testRevealPolicyIsEnforcedInCpp();
    void testSecretInputsRequestKeyboardProtection();
    void testAccessibilityDoesNotExposeHiddenSecrets();
    void testEditorIconAutoTypeAndReports();
    void testEditorBrowserOptions();
    void testEditorAttachments();
    void testEditorHistoryRestoreAndDelete();
    void testSelectionWhileEditingAsks();
    void testEditorTotpSetup();
    void testPasswordGenerator();
    void testEditorSshAgent();
    void testEditorColorsAndPluginData();
    void testEditorPasskey();
    void testGroupEditorEdit();
    void testGroupEditorCreate();
    void testGroupEditorPropertiesAndPluginData();
    void testGroupEditorCloneCancel();
    void testGroupEditorIconToChildren();
    void testSidebarGroupIconRefresh();
    void testTopBarActionsAndSearch();
    void testTopBarTabs();
    void testDatabasesAsMenuOrTabs();
    void testFavoritesAndSort();
    void testNewDatabaseWizardIsCovered();
    void testRootGroupHasItsOwnRow();
    void testGroupListsItsSubgroups();
    void testStandaloneGenerator();
    void testMenuActionsOpenQuickPages();
    void testReports();
    void testDatabaseSettings();
    void testDatabaseCredentials();
    void testDatabaseCredentialsWarnings();
    void testDatabaseEncryption();
    void testApplicationSettings();
    void testApplicationSettingsPages();
    void testContextMenus();
    void testDeleteToRecycleBin();
    void testEntryColorsInList();
    void testGroupExpansionPersisted();
    void testMoveEntryToGroup();
    void testTypeAheadAndKeyboard();
    void testSharedEngineAcrossTabs();
    void testThemeFileRoundTrip();
    void testThemeFileRejectsInvalidData();
    void testGeneratedPalettesAreReadable();
    void testAppearancePage();
    void testTagColorsAndStyle();
    void testThemeSwitchShowsSceneFirst();
    void testTagSearchBuildsListOnce();
    void testDetailsNeverShowPasswordPlaceholder();
    void testDetailsHonorHideUsernames();
    void testSessionOutlivesItsOwnDialog();
    void testTooltipsArePlainText();
    void testIndirectPlaceholdersStayMasked();
    void testLockOffersToSaveEdits();
    void testConcealedInputsKeepNoUndoHistory();
    void testNewFieldShowsCursor();
    void testTotpCodeBeforeSaving();
    void testNoSecretReachesTheScene();
    void testActiveTagIsMarked();
    void testExpiringNoticeOnUnlock();
    void testUndoAfterDelete();
    void testDatabaseHasItsOwnStyle();
    void testStartScreenWithNoDatabase();
    void testUnlockPasswordStaysOutOfQml();
    void testEveryIconExists();
    void testThemeStudioLeadsToSettings();
    void testScreenshots();

private:
    ModernUI::QuickDatabaseView* quickView() const;
    QuickBridge* bridge() const;
    QQuickItem* item(const QString& objectName) const;
    int rowOf(const QString& title) const;
    void selectEntry(const QString& title);
    QStringList qmlStringValues(bool skipTextInputs = false) const;
    static QQuickItem* findItem(QQuickItem* from, const QString& objectName);
    QQuickItem* editorInput(const QString& rowName) const;
    void openEditor(const QString& title);
    void openGroupEditor(Group* group);
    QVariantMap editorForm() const;
    bool saveEditor();
    void openSecuritySettings();
    bool saveDatabaseSettings();
    static QSharedPointer<QString> answerMessageBox(QMessageBox::ButtonRole role);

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

    QVERIFY(ModernUI::isModernAvailable());
    ModernUI::StartupResult result;
    QVERIFY(ModernUI::resolveStartupMode(QStringLiteral("modern"), result));
    QVERIFY(ModernUI::currentMode() == ModernUI::InterfaceMode::Modern);

    // Prompts of the Modern UI are answered through MessageBox::setNextAnswer, as the standard ones
    ModernUI::QuickMessageBox::setUseStandard(true);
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
    ModernUI::Appearance::reload();

    QVERIFY(m_dbFile.copyFromFile(QDir(KEEPASSX_TEST_DATA_DIR).absoluteFilePath("ModernUIDemo.kdbx")));
    m_mainWindow->openDatabase(m_dbFile.fileName(), QStringLiteral("a"));
    QTRY_VERIFY(m_tabWidget->currentDatabaseWidget());
    m_dbWidget = m_tabWidget->currentDatabaseWidget();
    QTRY_VERIFY_WITH_TIMEOUT(!m_dbWidget->isLocked(), 15000);
    QApplication::processEvents();
    // Every test needs the Qt Quick scene (not the Widgets fallback)
    QVERIFY(quickView());
    QVERIFY(quickView()->isReady());
}

void TestGuiModernUI::cleanup()
{
    // With Caps Lock on, the Classic PasswordWidget schedules its warning tooltip 150 ms ahead on a bare
    // `this` when its input gets focus, which closing the tab does (it shows the unlock page) right before
    // deleting it. Keep the run from crashing there: no more such timers, and the pending ones fire first.
    if (osUtils->isCapslockEnabled()) {
        for (auto widget : m_tabWidget->findChildren<PasswordWidget*>()) {
            for (auto edit : widget->findChildren<QLineEdit*>()) {
                edit->removeEventFilter(widget);
            }
        }
        QTest::qWait(250);
    }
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

ModernUI::QuickDatabaseView* TestGuiModernUI::quickView() const
{
    return m_dbWidget->findChild<ModernUI::QuickDatabaseView*>("modernQuickView");
}

QuickBridge* TestGuiModernUI::bridge() const
{
    auto view = quickView();
    return view ? view->bridge() : nullptr;
}

QQuickItem* TestGuiModernUI::findItem(QQuickItem* from, const QString& objectName)
{
    if (!from) {
        return nullptr;
    }
    if (from->objectName() == objectName) {
        return from;
    }
    // Visual children first: they include delegates and Loader items, and never an item that is already
    // detached and waiting for deferred deletion (e.g. the editor of a session that just closed)
    for (auto child : from->childItems()) {
        if (auto found = findItem(child, objectName)) {
            return found;
        }
    }
    for (auto child : from->findChildren<QQuickItem*>(objectName)) {
        if (child->window()) {
            return child;
        }
    }
    return nullptr;
}

QQuickItem* TestGuiModernUI::item(const QString& objectName) const
{
    auto view = quickView();
    return view ? findItem(view->rootItem(), objectName) : nullptr;
}

// The input inside an EditRow of the entry editor
QQuickItem* TestGuiModernUI::editorInput(const QString& rowName) const
{
    auto row = item(rowName);
    return row ? row->property("input").value<QQuickItem*>() : nullptr;
}

void TestGuiModernUI::openEditor(const QString& title)
{
    selectEntry(title);
    QVERIFY(m_dbWidget->currentSelectedEntry());
    // The standard edit action is redirected to the Qt Quick editor in the details column
    m_dbWidget->switchToEntryEdit();
    QTRY_VERIFY(bridge()->editor());
    QTRY_VERIFY(item("modernQuickEditor"));
    QCOMPARE(m_dbWidget->currentMode(), DatabaseWidget::Mode::ViewMode);
}

int TestGuiModernUI::rowOf(const QString& title) const
{
    auto model = bridge()->entryModel();
    const int role = model->roleNames().key("title");
    for (int row = 0; row < model->rowCount(); ++row) {
        if (model->index(row, 0).data(role).toString() == title) {
            return row;
        }
    }
    return -1;
}

void TestGuiModernUI::selectEntry(const QString& title)
{
    m_dbWidget->search(QStringLiteral("*"));
    QApplication::processEvents();
    const int row = rowOf(title);
    QVERIFY2(row >= 0, qPrintable(title));
    bridge()->selectEntry(row);
    QApplication::processEvents();
}

// Every string value reachable from the QML scene: all properties of all items plus the bridge
// With skipTextInputs, the editor's text inputs are left out: they hold the values being edited by design.
QStringList TestGuiModernUI::qmlStringValues(bool skipTextInputs) const
{
    QStringList values;
    auto collect = [&values, skipTextInputs](const QObject* object) {
        if (skipTextInputs && (object->inherits("QQuickTextInput") || object->inherits("QQuickTextEdit"))) {
            return;
        }
        const auto meta = object->metaObject();
        for (int i = 0; i < meta->propertyCount(); ++i) {
            // Object properties hold no string, and reading some of them (ComboBox.popup, ContextMenu.menu)
            // creates deferred objects outside of a real event
            if (meta->property(i).metaType().flags() & QMetaType::PointerToQObject) {
                continue;
            }
            const auto value = meta->property(i).read(object);
            if (value.canConvert<QString>()) {
                values << value.toString();
            } else if (value.canConvert<QStringList>()) {
                values << value.toStringList();
            }
        }
    };
    collect(bridge());
    if (auto editor = bridge()->editor()) {
        collect(editor);
    }
    auto root = quickView()->rootItem();
    collect(root);
    for (auto object : root->findChildren<QObject*>()) {
        collect(object);
    }
    // Delegates are children of the views' content items, not necessarily QObject children of the root
    QList<QQuickItem*> pending{root};
    while (!pending.isEmpty()) {
        auto next = pending.takeLast();
        collect(next);
        pending << next->childItems();
    }
    return values;
}

void TestGuiModernUI::testQuickViewInstalled()
{
    auto databaseView = m_dbWidget->findChild<ModernUI::DatabaseView*>("modernDatabaseView");
    QVERIFY(databaseView);
    auto view = quickView();
    QVERIFY(view);
    QCOMPARE(databaseView->quickView(), view);
    QTRY_VERIFY(view->isVisible());
    QVERIFY(view->isReady());
    // The scene is created from a component on the shared engine (not setSource), so check the root item
    QVERIFY(view->rootItem());
    QVERIFY(view->quickWidget()->errors().isEmpty());
    QVERIFY(item("modernQuickRoot"));

    // The Classic views are hidden but remain the data source
    QVERIFY(!m_dbWidget->groupView()->isVisible());
    QVERIFY(!m_dbWidget->entryView()->isVisible());
    QCOMPARE(bridge()->groupModel(), m_dbWidget->groupView()->model());
    QCOMPARE(bridge()->groupSelectionModel(), m_dbWidget->groupView()->selectionModel());
    QCOMPARE(bridge()->entryModel()->rowCount(), m_dbWidget->entryView()->model()->rowCount());
    QCOMPARE(bridge()->databaseName(), m_dbWidget->displayName());
}

void TestGuiModernUI::testSelectionIsShared()
{
    // QML -> Classic
    selectEntry(QStringLiteral("Demo Bank"));
    QVERIFY(m_dbWidget->currentSelectedEntry());
    QCOMPARE(m_dbWidget->currentSelectedEntry()->title(), QStringLiteral("Demo Bank"));
    QCOMPARE(bridge()->entryTitle(), QStringLiteral("Demo Bank"));
    auto list = item("modernQuickEntries");
    QVERIFY(list);
    QTRY_COMPARE(list->property("currentIndex").toInt(), rowOf(QStringLiteral("Demo Bank")));

    // Classic -> QML
    const int other = rowOf(QStringLiteral("Git Hosting"));
    QVERIFY(other >= 0);
    m_dbWidget->entryView()->setCurrentEntry(
        m_dbWidget->entryView()->entryFromIndex(m_dbWidget->entryView()->model()->index(other, 0)));
    QTRY_COMPARE(bridge()->currentRow(), other);
    QTRY_COMPARE(list->property("currentIndex").toInt(), other);
    QCOMPARE(item("modernQuickEntryTitle")->property("text").toString(), QStringLiteral("Git Hosting"));
}

void TestGuiModernUI::testClickSelectsEntry()
{
    m_dbWidget->search(QStringLiteral("*"));
    QApplication::processEvents();
    const int row = rowOf(QStringLiteral("Git Hosting"));
    QVERIFY(row >= 0);
    auto list = item("modernQuickEntries");
    QVERIFY(list);
    QMetaObject::invokeMethod(list, "positionViewAtIndex", Q_ARG(int, row), Q_ARG(int, 2 /* ListView.Center */));
    QQuickItem* delegate = nullptr;
    QTRY_VERIFY(QMetaObject::invokeMethod(list, "itemAtIndex", Q_RETURN_ARG(QQuickItem*, delegate), Q_ARG(int, row))
                && delegate);

    const auto center = delegate->mapToScene(QPointF(delegate->width() / 3, delegate->height() / 2)).toPoint();
    QTest::mouseClick(quickView()->quickWidget(), Qt::LeftButton, {}, center);
    QTRY_VERIFY(m_dbWidget->currentSelectedEntry());
    QTRY_COMPARE(m_dbWidget->currentSelectedEntry()->title(), QStringLiteral("Git Hosting"));
}

void TestGuiModernUI::testGroupSelectionIsShared()
{
    auto model = qobject_cast<GroupModel*>(bridge()->groupModel());
    QVERIFY(model);
    auto root = m_dbWidget->database()->rootGroup();
    QVERIFY(!root->children().isEmpty());
    auto group = root->children().first();
    // Same selection model as the TreeView in QML: selecting there is selecting in the Classic GroupView
    bridge()->groupSelectionModel()->setCurrentIndex(model->index(group), QItemSelectionModel::ClearAndSelect);
    QTRY_COMPARE(m_dbWidget->currentGroup(), group);
    QTRY_COMPARE(bridge()->listTitle(), group->name());
    // group/<view key>/<uuid>/<icon state>: the key keeps icons of different open databases apart in the shared
    // engine, the icon state makes a changed icon a new image
    const auto icon = bridge()->groupIcon(model->index(group));
    QVERIFY2(icon.startsWith(QStringLiteral("group/")), qPrintable(icon));
    QCOMPARE(icon.section(QLatin1Char('/'), 2, 2), group->uuidToHex());
    QCOMPARE(icon.section(QLatin1Char('/'), 3, 3), QString::number(group->iconNumber()));
}

void TestGuiModernUI::testSecretsNeverExposedToQml()
{
    selectEntry(QStringLiteral("Demo Bank"));
    auto entry = m_dbWidget->currentSelectedEntry();
    QVERIFY(entry);
    const auto password = entry->password();
    QVERIFY(!password.isEmpty());

    auto secret = item("modernQuickPassword");
    QVERIFY(secret);
    const auto hidePasswords = config()->get(Config::Security_HidePasswordPreviewPanel);
    config()->set(Config::Security_HidePasswordPreviewPanel, false); // so that the revealed state is tested too
    for (bool revealed : {false, true}) {
        secret->setProperty("revealed", revealed);
        QCOMPARE(secret->property("revealed").toBool(), revealed);
        QApplication::processEvents();
        for (const auto& value : qmlStringValues()) {
            QVERIFY2(!value.contains(password), "password reachable from QML");
        }
    }
    secret->setProperty("revealed", false);
    config()->set(Config::Security_HidePasswordPreviewPanel, hidePasswords);

    // Entries with a one-time password: the code is not reachable either
    m_dbWidget->search(QStringLiteral("*"));
    QApplication::processEvents();
    auto model = bridge()->entryModel();
    const int totpRole = model->roleNames().key("hasTotp");
    for (int row = 0; row < model->rowCount(); ++row) {
        if (model->index(row, 0).data(totpRole).toBool()) {
            bridge()->selectEntry(row);
            QApplication::processEvents();
            const auto code = bridge()->secretValue(QuickBridge::Secret::Totp);
            QVERIFY(!code.isEmpty());
            QVERIFY(bridge()->entryHasTotp());
            for (const auto& value : qmlStringValues()) {
                QVERIFY2(!value.contains(code), "TOTP code reachable from QML");
            }
            break;
        }
    }

    // secretValue() is C++ only: not a property, not invokable
    const auto meta = bridge()->metaObject();
    QCOMPARE(meta->indexOfMethod("secretValue(Secret)"), -1);
    QCOMPARE(meta->indexOfMethod(QMetaObject::normalizedSignature("secretValue(ModernUI::QuickBridge::Secret)")), -1);
}

void TestGuiModernUI::testSecretTextMasksByDefault()
{
    selectEntry(QStringLiteral("Demo Bank"));
    auto secret = qobject_cast<ModernUI::SecretText*>(item("modernQuickPassword"));
    QVERIFY(secret);
    QVERIFY(!secret->revealed());
    // Revealing needs the preview panel setting to allow it (enforced by the item itself)
    const auto hidePasswords = config()->get(Config::Security_HidePasswordPreviewPanel);
    config()->set(Config::Security_HidePasswordPreviewPanel, false);
    secret->setRevealed(true);
    QVERIFY(secret->revealed());
    // Moving to another entry hides the password again
    selectEntry(QStringLiteral("Git Hosting"));
    QTRY_VERIFY(!secret->revealed());
    config()->set(Config::Security_HidePasswordPreviewPanel, hidePasswords);
    // Reveal is offered only when the preview panel setting allows it
    QCOMPARE(bridge()->passwordRevealAllowed(), !config()->get(Config::Security_HidePasswordPreviewPanel).toBool());
}

void TestGuiModernUI::testCopyToast()
{
    auto toast = item("modernQuickToast");
    QVERIFY(toast);
    QVERIFY(!toast->property("showing").toBool());
    // Driven by the Clipboard countdown signal; the real clipboard is not touched
    emit clipboard() -> updateCountdown(60, QStringLiteral("Clearing the clipboard in 6 seconds…"));
    QTRY_VERIFY(toast->property("showing").toBool());
    QCOMPARE(toast->property("message").toString(), QStringLiteral("Clearing the clipboard in 6 seconds…"));
    emit clipboard() -> updateCountdown(-1, QString());
    QTRY_COMPARE(toast->property("title").toString(), QStringLiteral("Clipboard cleared"));
    QTRY_VERIFY_WITH_TIMEOUT(!toast->property("showing").toBool(), 4000);
}

void TestGuiModernUI::testLockClearsDetails()
{
    selectEntry(QStringLiteral("Demo Bank"));
    QVERIFY(bridge()->hasEntry());
    QVERIFY(m_dbWidget->lock());
    QTRY_VERIFY(m_dbWidget->isLocked());
    QTRY_VERIFY(!bridge()->hasEntry());
    QVERIFY(bridge()->entryTitle().isEmpty());
    QVERIFY(bridge()->secretValue(QuickBridge::Secret::Password).isEmpty());
}

void TestGuiModernUI::testThemeFollowsApplicationTheme()
{
    auto root = item("modernQuickRoot");
    QVERIFY(root);
    for (const auto& theme : {QStringLiteral("dark"), QStringLiteral("light")}) {
        config()->set(Config::GUI_ApplicationTheme, theme);
        kpxcApp->applyTheme();
        QApplication::processEvents();
        const auto expected = ModernUI::Theme::current().colors().content;
        QTRY_COMPARE(root->property("color").value<QColor>(), expected);
    }
}

void TestGuiModernUI::testEditorOpensForEditAndNew()
{
    openEditor(QStringLiteral("Demo Bank"));
    auto entry = m_dbWidget->currentSelectedEntry();
    auto editor = bridge()->editor();
    QVERIFY(!editor->creating());
    QCOMPARE(editor->title(), entry->title());
    QTRY_COMPARE(item("modernQuickEditorTitle")->property("text").toString(), entry->title());
    QCOMPARE(editorInput("modernQuickEditorUsername")->property("text").toString(), entry->username());
    QCOMPARE(editorInput("modernQuickEditorUrl")->property("text").toString(), entry->url());
    // The details view is hidden while editing
    QVERIFY(item("modernQuickEditorLoader")->property("active").toBool());

    // Cancel without changes closes immediately and shows the entry again
    QMetaObject::invokeMethod(item("modernQuickEditorCancel"), "clicked");
    QTRY_VERIFY(!bridge()->editor());
    QTRY_VERIFY(!item("modernQuickEditor"));
    QCOMPARE(m_dbWidget->currentSelectedEntry(), entry);

    // New entry: same editor in "creating" mode, in the current group
    m_dbWidget->createEntry();
    QTRY_VERIFY(bridge()->editor());
    QVERIFY(bridge()->editor()->creating());
    QTRY_VERIFY(item("modernQuickEditor"));
    QVERIFY(item("modernQuickEditorTitle")->property("text").toString().isEmpty());

    // Cancelling a modified editor asks first; "Cancel" keeps editing, "Discard" closes
    bridge()->editor()->setModified(true);
    MessageBox::setNextAnswer(MessageBox::Cancel);
    bridge()->editor()->cancel();
    QVERIFY(bridge()->editor());
    MessageBox::setNextAnswer(MessageBox::Discard);
    bridge()->editor()->cancel();
    QTRY_VERIFY(!bridge()->editor());
}

void TestGuiModernUI::testEditorSave()
{
    // An entry with a one-time password: its settings are kept although the editor does not show them
    m_dbWidget->search(QStringLiteral("*"));
    QApplication::processEvents();
    Entry* entry = nullptr;
    for (auto candidate : m_dbWidget->database()->rootGroup()->entriesRecursive()) {
        if (candidate->hasTotp() && !candidate->isRecycled()) {
            entry = candidate;
            break;
        }
    }
    QVERIFY(entry);
    const auto totpKey = entry->totpSettings()->key;
    const int history = entry->historyItems().size();
    openEditor(entry->title());
    QCOMPARE(m_dbWidget->currentSelectedEntry(), entry);
    QVERIFY(bridge()->editor()->hasTotp());

    item("modernQuickEditorTitle")->setProperty("text", QStringLiteral("Renamed Entry"));
    editorInput("modernQuickEditorUsername")->setProperty("text", QStringLiteral("new-user"));
    editorInput("modernQuickEditorPassword")->setProperty("text", QStringLiteral("synthetic-Pass-123"));

    // Add a protected custom field
    auto editorItem = item("modernQuickEditor");
    QVERIFY(QMetaObject::invokeMethod(editorItem, "addField"));
    QQuickItem* field = nullptr;
    QTRY_VERIFY((field = item("modernQuickEditorField")));
    findItem(field, "modernQuickFieldName")->setProperty("text", QStringLiteral("Account number"));
    findItem(field, "modernQuickFieldValue")->setProperty("text", QStringLiteral("0000-1111"));
    field->setProperty("isProtected", true);

    QVariant saved;
    QVERIFY(QMetaObject::invokeMethod(editorItem, "save", Q_RETURN_ARG(QVariant, saved)));
    QVERIFY(saved.toBool());
    QTRY_VERIFY(!bridge()->editor());

    QCOMPARE(entry->title(), QStringLiteral("Renamed Entry"));
    QCOMPARE(entry->username(), QStringLiteral("new-user"));
    QCOMPARE(entry->password(), QStringLiteral("synthetic-Pass-123"));
    QCOMPARE(entry->attributes()->value(QStringLiteral("Account number")), QStringLiteral("0000-1111"));
    QVERIFY(entry->attributes()->isProtected(QStringLiteral("Account number")));
    QCOMPARE(entry->historyItems().size(), history + 1);
    QVERIFY(entry->hasTotp());
    QCOMPARE(entry->totpSettings()->key, totpKey);
    QVERIFY(m_dbWidget->database()->isModified());
    QCOMPARE(m_dbWidget->currentSelectedEntry(), entry);
}

void TestGuiModernUI::testEditorMultilineFields()
{
    // Synthetic multi-line values, one plain and one protected
    auto entry = m_dbWidget->database()->rootGroup()->entries().first();
    const auto codes = QStringLiteral("code-1111\ncode-2222");
    const auto secret = QStringLiteral("synthetic-line-1\nsynthetic-line-2");
    entry->attributes()->set(QStringLiteral("Recovery codes"), codes);
    entry->attributes()->set(QStringLiteral("Secret block"), secret, true);
    openEditor(entry->title());

    QQuickItem* codesRow = nullptr;
    QQuickItem* secretRow = nullptr;
    // Repeater delegates are children in the item tree only
    std::function<void(QQuickItem*, QList<QQuickItem*>&)> collectRows = [&](QQuickItem* from, auto& rows) {
        for (auto child : from->childItems()) {
            if (child->objectName() == QStringLiteral("modernQuickEditorField")) {
                rows << child;
            }
            collectRows(child, rows);
        }
    };
    auto findRows = [&] {
        QList<QQuickItem*> rows;
        collectRows(item("modernQuickEditor"), rows);
        for (auto row : rows) {
            const auto name = findItem(row, "modernQuickFieldName")->property("text").toString();
            if (name == QStringLiteral("Recovery codes")) {
                codesRow = row;
            } else if (name == QStringLiteral("Secret block")) {
                secretRow = row;
            }
        }
        return codesRow && secretRow;
    };
    QTRY_VERIFY(findRows());

    // The whole value is loaded and shown on several lines
    auto codesInput = findItem(codesRow, "modernQuickFieldValue");
    QCOMPARE(codesInput->property("text").toString(), codes);
    QVERIFY(codesInput->property("lineCount").toInt() >= 2);
    QTRY_VERIFY(codesRow->height() > 64);

    // A hidden protected value is masked and not editable until revealed
    auto secretInput = findItem(secretRow, "modernQuickFieldValue");
    QVERIFY(!secretInput->isVisible());
    QVERIFY(findItem(secretRow, "modernQuickFieldMask")->isVisible());
    // The hidden input does not hold the value (nothing for accessibility clients to read)
    QCOMPARE(secretInput->property("text").toString(), QString());
    QVERIFY(!qmlStringValues(true).join(QStringLiteral("|")).contains(QStringLiteral("synthetic-line")));
    secretRow->setProperty("revealed", true);
    QTRY_VERIFY(secretInput->isVisible());
    QCOMPARE(secretInput->property("text").toString(), secret);
    // Hidden again: the value goes back to C++ and is kept for saving
    secretRow->setProperty("revealed", false);
    QCOMPARE(secretInput->property("text").toString(), QString());
    QVERIFY(findItem(secretRow, "modernQuickFieldMask")->isVisible());

    // Return adds a line
    codesInput->forceActiveFocus();
    codesInput->setProperty("cursorPosition", codes.size());
    QTest::keyClick(quickView()->quickWidget(), Qt::Key_Return);
    QTest::keyClicks(quickView()->quickWidget(), QStringLiteral("code-3333"));
    QVERIFY(bridge()->editor()->property("modified").toBool());

    QVERIFY(saveEditor());
    QCOMPARE(entry->attributes()->value(QStringLiteral("Recovery codes")), codes + QStringLiteral("\ncode-3333"));
    QCOMPARE(entry->attributes()->value(QStringLiteral("Secret block")), secret);
    QVERIFY(entry->attributes()->isProtected(QStringLiteral("Secret block")));
}

void TestGuiModernUI::testEditorCreatesEntry()
{
    auto group = m_dbWidget->currentGroup();
    QVERIFY(group);
    const int count = group->entries().size();
    m_dbWidget->createEntry();
    QTRY_VERIFY(item("modernQuickEditor"));
    item("modernQuickEditorTitle")->setProperty("text", QStringLiteral("Synthetic Service"));
    editorInput("modernQuickEditorUrl")->setProperty("text", QStringLiteral("https://service.example.com"));
    item("modernQuickEditorExpires")->setProperty("checked", true);
    item("modernQuickEditorExpiry")->setProperty("text", QStringLiteral("2030-01-31"));
    QVariant saved;
    QVERIFY(QMetaObject::invokeMethod(item("modernQuickEditor"), "save", Q_RETURN_ARG(QVariant, saved)));
    QVERIFY(saved.toBool());
    QTRY_VERIFY(!bridge()->editor());

    QCOMPARE(group->entries().size(), count + 1);
    auto entry = group->entries().last();
    QCOMPARE(entry->title(), QStringLiteral("Synthetic Service"));
    QCOMPARE(entry->url(), QStringLiteral("https://service.example.com"));
    QVERIFY(entry->timeInfo().expires());
    QCOMPARE(entry->timeInfo().expiryTime().toLocalTime().date(), QDate(2030, 1, 31));
    QCOMPARE(m_dbWidget->currentSelectedEntry(), entry);
}

void TestGuiModernUI::testEditorValidation()
{
    openEditor(QStringLiteral("Demo Bank"));
    auto entry = m_dbWidget->currentSelectedEntry();
    const auto title = entry->title();
    auto editorItem = item("modernQuickEditor");
    QVERIFY(QMetaObject::invokeMethod(editorItem, "addField"));
    QQuickItem* field = nullptr;
    QTRY_VERIFY((field = item("modernQuickEditorField")));
    item("modernQuickEditorTitle")->setProperty("text", QStringLiteral("Should not be saved"));

    auto trySave = [&]() {
        QVariant saved;
        QMetaObject::invokeMethod(editorItem, "save", Q_RETURN_ARG(QVariant, saved));
        return saved.toBool();
    };
    // Unnamed field
    QVERIFY(!trySave());
    QVERIFY(!bridge()->editor()->error().isEmpty());
    QTRY_VERIFY(item("modernQuickEditorError")->isVisible());
    // Reserved name
    findItem(field, "modernQuickFieldName")->setProperty("text", QStringLiteral("Password"));
    QVERIFY(!trySave());
    QVERIFY(bridge()->editor()->error().contains(QStringLiteral("Password")));
    // Invalid expiry date
    findItem(field, "modernQuickFieldName")->setProperty("text", QStringLiteral("Unique"));
    item("modernQuickEditorExpires")->setProperty("checked", true);
    item("modernQuickEditorExpiry")->setProperty("text", QStringLiteral("2030-13-45"));
    QVERIFY(!trySave());
    QVERIFY(bridge()->editor());
    QCOMPARE(entry->title(), title);
    QVERIFY(!m_dbWidget->database()->isModified());

    MessageBox::setNextAnswer(MessageBox::Discard);
    bridge()->editor()->cancel();
    QTRY_VERIFY(!bridge()->editor());
}

void TestGuiModernUI::testEditorSecretsOnlyInInputs()
{
    openEditor(QStringLiteral("Demo Bank"));
    auto entry = m_dbWidget->currentSelectedEntry();
    const auto password = entry->password();
    QVERIFY(!password.isEmpty());

    // The password is written by C++ straight into the masked input...
    auto input = editorInput("modernQuickEditorPassword");
    QVERIFY(input);
    QTRY_COMPARE(input->property("text").toString(), password);
    QCOMPARE(input->property("echoMode").toInt(), 2 /* TextInput.Password */);
    const auto hints = input->property("inputMethodHints").toInt();
    QVERIFY(hints & Qt::ImhSensitiveData);
    QVERIFY(hints & Qt::ImhNoPredictiveText);

    // ...and nowhere else: not in the editor session, the bridge or any other item of the scene
    for (const auto& value : qmlStringValues(true)) {
        QVERIFY2(!value.contains(password), "password reachable outside the editor input");
    }
    // The session object has no property that could carry a secret value
    const auto meta = bridge()->editor()->metaObject();
    QCOMPARE(meta->indexOfProperty("password"), -1);

    // Revealing switches the echo mode only
    item("modernQuickEditorPassword")->setProperty("revealed", true);
    QCOMPARE(input->property("echoMode").toInt(), 0 /* TextInput.Normal */);
    QVERIFY(QMetaObject::invokeMethod(item("modernQuickEditorCancel"), "clicked"));
    QTRY_VERIFY(!bridge()->editor());
    // The inputs holding the password are destroyed with the editor
    QTRY_VERIFY(!item("modernQuickEditorPassword"));
}

void TestGuiModernUI::testEditorClosesOnLock()
{
    openEditor(QStringLiteral("Demo Bank"));
    // A real lock with unsaved edits: the bridge asks first (see testLockOffersToSaveEdits). "Discard" drops
    // them and the database itself is not changed.
    item("modernQuickEditorTitle")->setProperty("text", QStringLiteral("Unsaved"));
    bridge()->editor()->setModified(true);
    QVERIFY(ModernUI::DatabaseView::isEditModified(m_dbWidget));
    QVERIFY(!m_dbWidget->database()->isModified());
    MessageBox::setNextAnswer(MessageBox::Discard);
    // Not modified, so the Classic lock asks nothing more and goes through
    QVERIFY(m_dbWidget->lock());
    QTRY_VERIFY(m_dbWidget->isLocked());
    QTRY_VERIFY(!bridge()->editor());
    QTRY_VERIFY(!item("modernQuickEditor"));
}

void TestGuiModernUI::testDatabaseTextIsPlainText()
{
    // Every Text of the QML sources states its format: database content must never be parsed as HTML
    // (a title like <img src="http://..."> would otherwise be fetched). Only the two texts that show
    // KeePassXC's own translated rich text may differ, and they say so explicitly.
    static const QRegularExpression textElement(QStringLiteral("(?<![A-Za-z_.])Text\\s*\\{"));
    int checked = 0;
    for (const auto& name : QDir(QStringLiteral(":/modernquick")).entryList({QStringLiteral("*.qml")})) {
        QFile file(QStringLiteral(":/modernquick/") + name);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto source = QString::fromUtf8(file.readAll());
        auto it = textElement.globalMatch(source);
        while (it.hasNext()) {
            const auto match = it.next();
            // Not in a comment
            const int lineStart = source.lastIndexOf(QLatin1Char('\n'), match.capturedStart()) + 1;
            if (source.mid(lineStart, match.capturedStart() - lineStart).contains(QStringLiteral("//"))) {
                continue;
            }
            int depth = 0;
            int end = match.capturedEnd() - 1;
            for (; end < source.size(); ++end) {
                if (source[end] == QLatin1Char('{')) {
                    ++depth;
                } else if (source[end] == QLatin1Char('}') && --depth == 0) {
                    break;
                }
            }
            const auto block = source.mid(match.capturedStart(), end - match.capturedStart());
            QVERIFY2(
                block.contains(QStringLiteral("textFormat")),
                qPrintable(
                    QStringLiteral("%1: Text without textFormat near offset %2").arg(name).arg(match.capturedStart())));
            ++checked;
        }
    }
    QVERIFY(checked > 100);

    // And in the running scene: markup in entry data is shown as typed
    auto entry = m_dbWidget->currentGroup()->entries().first();
    const auto markup = QStringLiteral("<b>Bold</b><img src=\"http://127.0.0.1:9/beacon.png\">");
    entry->beginUpdate();
    entry->setTitle(markup);
    entry->setUsername(markup);
    entry->endUpdate();
    m_dbWidget->entryView()->setCurrentEntry(entry);
    QTRY_COMPARE(bridge()->entryTitle(), markup);
    QApplication::processEvents();
    const int blocked = ModernUI::QuickDatabaseView::blockedRequests();
    std::function<void(QQuickItem*)> check = [&](QQuickItem* parent) {
        for (auto child : parent->childItems()) {
            if (child->inherits("QQuickText") && child->property("text").toString().contains(QStringLiteral("<img"))) {
                QCOMPARE(child->property("textFormat").toInt(), 0 /* Text.PlainText */);
            }
            check(child);
        }
    };
    check(quickView()->rootItem());
    QTest::qWait(100);
    QCOMPARE(ModernUI::QuickDatabaseView::blockedRequests(), blocked); // nothing even tried to load
}

void TestGuiModernUI::testSceneIsOffline()
{
    // Second barrier: whatever a scene asks for, the engine does not reach the network or other URLs
    const int blocked = ModernUI::QuickDatabaseView::blockedRequests();
    QQmlComponent component(ModernUI::QuickDatabaseView::sharedEngine());
    component.setData("import QtQuick\n"
                      "Item {\n"
                      "    Text { textFormat: Text.StyledText; text: '<img src=\"http://127.0.0.1:9/a.png\">' }\n"
                      "    Image { source: 'http://127.0.0.1:9/b.png' }\n"
                      "    Image { objectName: 'local'; source: 'file:///etc/hosts' }\n"
                      "}\n",
                      QUrl(QStringLiteral("qrc:/modernquick/OfflineProbe.qml")));
    QScopedPointer<QObject> probe(component.create());
    QVERIFY2(probe, qPrintable(component.errorString()));
    QTRY_VERIFY(ModernUI::QuickDatabaseView::blockedRequests() >= blocked + 2);
}

void TestGuiModernUI::testEntryModelIsClosed()
{
    // The list model given to QML has one column and its own roles; the Classic model behind it (password
    // and notes columns) cannot be reached through it
    m_dbWidget->search(QStringLiteral("*"));
    QApplication::processEvents();
    auto model = bridge()->entryModel();
    QVERIFY(model->rowCount() > 0);
    QCOMPARE(model->columnCount(), 1);
    QVERIFY(!model->property("sourceModel").isValid());
    QVERIFY(!model->inherits("QAbstractProxyModel"));
    QStringList passwords;
    for (auto entry : m_dbWidget->database()->rootGroup()->entriesRecursive()) {
        if (!entry->password().isEmpty()) {
            passwords << entry->password();
        }
    }
    QVERIFY(!passwords.isEmpty());
    const auto roles = model->roleNames();
    for (int row = 0; row < model->rowCount(); ++row) {
        // Roles of the Classic model answer nothing
        for (int role = 0; role < Qt::UserRole + 100; ++role) {
            QVERIFY(!model->index(row, 0).data(role).isValid());
        }
        for (int column = 1; column < 12; ++column) {
            QVERIFY(!model->index(row, column).isValid());
        }
        for (auto it = roles.cbegin(); it != roles.cend(); ++it) {
            const auto value = model->index(row, 0).data(it.key()).toString();
            for (const auto& password : asConst(passwords)) {
                QVERIFY2(value != password, "password in an entry model role");
            }
        }
    }
}

void TestGuiModernUI::testRevealPolicyIsEnforcedInCpp()
{
    // "Hide passwords in the entry preview panel" is not only a hidden button: the item refuses to reveal
    selectEntry(QStringLiteral("Demo Bank"));
    auto secret = item("modernQuickPassword");
    QVERIFY(secret);
    const auto hidePasswords = config()->get(Config::Security_HidePasswordPreviewPanel);
    config()->set(Config::Security_HidePasswordPreviewPanel, true);
    secret->setProperty("revealed", true);
    QVERIFY(!secret->property("revealed").toBool());
    config()->set(Config::Security_HidePasswordPreviewPanel, false);
    secret->setProperty("revealed", true);
    QVERIFY(secret->property("revealed").toBool());
    secret->setProperty("revealed", false);
    config()->set(Config::Security_HidePasswordPreviewPanel, hidePasswords);
}

void TestGuiModernUI::testSecretInputsRequestKeyboardProtection()
{
    // Secret inputs report their focus to the input guard (OSUtils::setUserInputProtection, as PasswordWidget)
    auto guard = qobject_cast<ModernUI::QuickInputGuard*>(ModernUI::QuickDatabaseView::sharedEngine()
                                                              ->rootContext()
                                                              ->contextProperty(QStringLiteral("inputGuard"))
                                                              .value<QObject*>());
    QVERIFY(guard);
    openEditor(QStringLiteral("Demo Bank"));
    quickView()->quickWidget()->setFocus();
    auto password = editorInput("modernQuickEditorPassword");
    auto username = editorInput("modernQuickEditorUsername");
    QVERIFY(password && username);
    username->forceActiveFocus();
    QTRY_VERIFY(username->hasActiveFocus());
    QVERIFY(!guard->active());
    password->forceActiveFocus();
    QTRY_VERIFY(password->hasActiveFocus());
    QTRY_VERIFY(guard->active());
    username->forceActiveFocus();
    QTRY_VERIFY(!guard->active());
    // Closing the editor with the secret input focused ends the protection too
    password->forceActiveFocus();
    QTRY_VERIFY(guard->active());
    QVERIFY(QMetaObject::invokeMethod(item("modernQuickEditorCancel"), "clicked"));
    QTRY_VERIFY(!bridge()->editor());
    QTRY_VERIFY(!guard->active());
}

void TestGuiModernUI::testAccessibilityDoesNotExposeHiddenSecrets()
{
    // What assistive technology (and any process using the accessibility API) can read from the scene:
    // with the editor open and nothing revealed, neither the password nor a protected field value
    QAccessible::setActive(true);
    openEditor(QStringLiteral("Demo Bank"));
    auto entry = m_dbWidget->currentSelectedEntry();
    const auto password = entry->password();
    const auto pin = entry->attributes()->value(QStringLiteral("PIN"));
    QVERIFY(!password.isEmpty());
    QVERIFY(!pin.isEmpty());
    QVERIFY(entry->attributes()->isProtected(QStringLiteral("PIN")));
    QTRY_VERIFY(item("modernQuickEditorField"));

    auto accessibleTexts = [this] {
        QStringList texts;
        std::function<void(QQuickItem*)> collect = [&](QQuickItem* parent) {
            // Every item is asked directly, also the invisible ones a tree walk might skip
            if (auto iface = QAccessible::queryAccessibleInterface(parent)) {
                texts << iface->text(QAccessible::Name) << iface->text(QAccessible::Value)
                      << iface->text(QAccessible::Description);
                if (auto text = iface->textInterface()) {
                    texts << text->text(0, text->characterCount());
                }
            }
            for (auto child : parent->childItems()) {
                collect(child);
            }
        };
        collect(quickView()->rootItem());
        return texts.join(QLatin1Char('\n'));
    };

    auto hidden = accessibleTexts();
    QVERIFY(hidden.contains(entry->username())); // the probe does read input values
    QVERIFY2(!hidden.contains(password), "password readable through accessibility");
    QVERIFY2(!hidden.contains(pin), "hidden protected field readable through accessibility");

    // Revealed by the user, the protected value is on screen and readable; hidden again, it is gone
    QQuickItem* pinRow = nullptr;
    std::function<void(QQuickItem*)> findRow = [&](QQuickItem* parent) {
        for (auto child : parent->childItems()) {
            if (child->objectName() == QStringLiteral("modernQuickEditorField")
                && findItem(child, "modernQuickFieldName")->property("text").toString() == QStringLiteral("PIN")) {
                pinRow = child;
            }
            findRow(child);
        }
    };
    findRow(item("modernQuickEditor"));
    QVERIFY(pinRow);
    pinRow->setProperty("revealed", true);
    QVERIFY(accessibleTexts().contains(pin));
    pinRow->setProperty("revealed", false);
    QVERIFY(!accessibleTexts().contains(pin));
    // Nothing was edited: the entry keeps its value and the editor is not marked as modified
    QVERIFY(!bridge()->editor()->modified());
    QVERIFY(saveEditor());
    QCOMPARE(entry->attributes()->value(QStringLiteral("PIN")), pin);
    QVERIFY(entry->attributes()->isProtected(QStringLiteral("PIN")));
}

void TestGuiModernUI::openGroupEditor(Group* group)
{
    m_dbWidget->groupView()->setCurrentGroup(group);
    QApplication::processEvents();
    // The standard "Edit group" action is redirected to the Qt Quick group editor
    m_dbWidget->switchToGroupEdit();
    QTRY_VERIFY(bridge()->groupEditor());
    QTRY_VERIFY(item("modernQuickGroupEditor"));
    QCOMPARE(m_dbWidget->currentMode(), DatabaseWidget::Mode::ViewMode);
}

// The entry editor's form as QML builds it (input items included), for tests that adjust one value
QVariantMap TestGuiModernUI::editorForm() const
{
    QVariant form;
    QMetaObject::invokeMethod(item("modernQuickEditor"), "form", Q_RETURN_ARG(QVariant, form));
    return form.value<QJSValue>().toVariant().toMap();
}

bool TestGuiModernUI::saveEditor()
{
    QVariant saved;
    QMetaObject::invokeMethod(item("modernQuickEditor"), "save", Q_RETURN_ARG(QVariant, saved));
    if (!saved.toBool() && bridge()->editor()) {
        qWarning("save refused: %s", qPrintable(bridge()->editor()->error()));
    }
    return saved.toBool();
}

void TestGuiModernUI::testEditorIconAutoTypeAndReports()
{
    openEditor(QStringLiteral("Demo Bank"));
    auto entry = m_dbWidget->currentSelectedEntry();
    auto editorItem = item("modernQuickEditor");
    QVERIFY(item("modernQuickIconGrid"));
    editorItem->setProperty("iconNumber", 12);
    editorItem->setProperty("iconUuid", QString());
    item("modernQuickEditorAutoTypeEnabled")->setProperty("checked", true);
    item("modernQuickEditorCustomSequence")->setProperty("checked", true);
    item("modernQuickEditorSequence")->setProperty("text", QStringLiteral("{USERNAME}{TAB}{PASSWORD}{ENTER}"));
    item("modernQuickEditorExcludeReports")->setProperty("checked", true);

    auto form = editorForm();
    form.insert(QStringLiteral("associations"),
                QVariantList{QVariantMap{{"window", "Demo Bank - Login*"}, {"sequence", ""}},
                             QVariantMap{{"window", "  "}, {"sequence", ""}}});
    QVERIFY(bridge()->editor()->save(form));
    QTRY_VERIFY(!bridge()->editor());

    QCOMPARE(entry->iconNumber(), 12);
    QVERIFY(entry->autoTypeEnabled());
    QCOMPARE(entry->defaultAutoTypeSequence(), QStringLiteral("{USERNAME}{TAB}{PASSWORD}{ENTER}"));
    QCOMPARE(entry->autoTypeAssociations()->size(), 1); // empty rows are dropped (removeEmpty)
    QCOMPARE(entry->autoTypeAssociations()->get(0).window, QStringLiteral("Demo Bank - Login*"));
    QVERIFY(entry->excludeFromReports());

    // The editor shows the saved values next time
    openEditor(QStringLiteral("Demo Bank"));
    QCOMPARE(item("modernQuickEditor")->property("iconNumber").toInt(), 12);
    QVERIFY(item("modernQuickEditorCustomSequence")->property("checked").toBool());
    QCOMPARE(bridge()->editor()->associations().size(), 1);
    QMetaObject::invokeMethod(item("modernQuickEditorCancel"), "clicked");
    QTRY_VERIFY(!bridge()->editor());
}

void TestGuiModernUI::testEditorBrowserOptions()
{
    config()->set(Config::Browser_Enabled, true);
    openEditor(QStringLiteral("Demo Bank"));
    auto entry = m_dbWidget->currentSelectedEntry();
    QVERIFY(bridge()->editor()->browserAvailable());
    QTRY_VERIFY(item("modernQuickEditorBrowser")->isVisible());
    auto form = editorForm();
    form.insert(QStringLiteral("browser"), QVariantMap{{BrowserService::OPTION_SKIP_AUTO_SUBMIT, true}});
    QVERIFY(bridge()->editor()->save(form));
    QCOMPARE(entry->customData()->value(BrowserService::OPTION_SKIP_AUTO_SUBMIT), TRUE_STR);
    // An option left off and never set is not written (as in the standard editor)
    QVERIFY(!entry->customData()->contains(BrowserService::OPTION_HIDE_ENTRY));
    config()->set(Config::Browser_Enabled, false);
}

void TestGuiModernUI::testEditorAttachments()
{
    openEditor(QStringLiteral("Demo Bank"));
    auto entry = m_dbWidget->currentSelectedEntry();
    // Synthetic attachments, added directly (the file dialog is not driven in tests)
    entry->attachments()->set(QStringLiteral("notes.txt"), QByteArray("synthetic"));
    entry->attachments()->set(QStringLiteral("old.bin"), QByteArray(16, 'x'));
    MessageBox::setNextAnswer(MessageBox::Discard);
    bridge()->editor()->cancel();
    QTRY_VERIFY(!bridge()->editor());

    openEditor(QStringLiteral("Demo Bank"));
    auto editor = bridge()->editor();
    QCOMPARE(editor->attachmentCount(), 2);
    QVERIFY(editor->renameAttachment(QStringLiteral("notes.txt"), QStringLiteral("readme.txt")));
    QVERIFY(!editor->renameAttachment(QStringLiteral("readme.txt"), QStringLiteral("old.bin"))); // name taken
    MessageBox::setNextAnswer(MessageBox::Remove);
    editor->removeAttachment(QStringLiteral("old.bin"));
    QCOMPARE(editor->attachmentCount(), 1);
    // Nothing is committed before Save
    QVERIFY(entry->attachments()->hasKey(QStringLiteral("old.bin")));
    QVERIFY(saveEditor());
    QTRY_VERIFY(!bridge()->editor());
    QCOMPARE(entry->attachments()->keys(), QStringList{QStringLiteral("readme.txt")});
    QCOMPARE(entry->attachments()->value(QStringLiteral("readme.txt")), QByteArray("synthetic"));
}

void TestGuiModernUI::testEditorHistoryRestoreAndDelete()
{
    openEditor(QStringLiteral("Demo Bank"));
    auto entry = m_dbWidget->currentSelectedEntry();
    const auto originalTitle = entry->title();
    const auto originalPassword = entry->password();
    item("modernQuickEditorTitle")->setProperty("text", QStringLiteral("Demo Bank (renamed)"));
    editorInput("modernQuickEditorPassword")->setProperty("text", QStringLiteral("synthetic-new-1"));
    QVERIFY(saveEditor());
    QTRY_VERIFY(!bridge()->editor());
    const int history = entry->historyItems().size();
    QVERIFY(history >= 1);

    // Restore the newest previous version: the editor reloads with its values; nothing changes until Save
    openEditor(QStringLiteral("Demo Bank (renamed)"));
    const auto versions = bridge()->editor()->history();
    QCOMPARE(versions.size(), history);
    bridge()->editor()->restoreHistory(versions.first().toMap().value("index").toInt());
    QTRY_COMPARE(item("modernQuickEditorTitle")->property("text").toString(), originalTitle);
    QTRY_COMPARE(editorInput("modernQuickEditorPassword")->property("text").toString(), originalPassword);
    QVERIFY(item("modernQuickEditorRestored")->isVisible());
    QVERIFY(bridge()->editor()->modified());
    QCOMPARE(entry->title(), QStringLiteral("Demo Bank (renamed)"));
    QVERIFY(saveEditor());
    QTRY_VERIFY(!bridge()->editor());
    QCOMPARE(entry->title(), originalTitle);
    QCOMPARE(entry->password(), originalPassword);
    QCOMPARE(entry->historyItems().size(), history + 1);

    // Delete one version, then save: the history shrinks
    openEditor(originalTitle);
    const int before = entry->historyItems().size();
    bridge()->editor()->deleteHistory(0);
    QCOMPARE(bridge()->editor()->history().size(), before - 1);
    QCOMPARE(entry->historyItems().size(), before); // applied on save only
    QVERIFY(saveEditor());
    QTRY_VERIFY(!bridge()->editor());
    QCOMPARE(entry->historyItems().size(), before - 1);
}

void TestGuiModernUI::testSelectionWhileEditingAsks()
{
    openEditor(QStringLiteral("Demo Bank"));
    auto edited = m_dbWidget->currentSelectedEntry();
    bridge()->editor()->setModified(true);
    const int other = rowOf(QStringLiteral("Git Hosting"));
    // Cancel keeps editing and selects the edited entry again
    MessageBox::setNextAnswer(MessageBox::Cancel);
    bridge()->selectEntry(other);
    QTRY_COMPARE(m_dbWidget->currentSelectedEntry(), edited);
    QVERIFY(bridge()->editor());
    // Discard closes the editor and keeps the new selection
    MessageBox::setNextAnswer(MessageBox::Discard);
    bridge()->selectEntry(other);
    QTRY_VERIFY(!bridge()->editor());
    QCOMPARE(m_dbWidget->currentSelectedEntry()->title(), QStringLiteral("Git Hosting"));
}

void TestGuiModernUI::testPasswordGenerator()
{
    openEditor(QStringLiteral("Demo Bank"));
    auto entry = m_dbWidget->currentSelectedEntry();
    const auto oldPassword = entry->password();
    QVERIFY(QMetaObject::invokeMethod(item("modernQuickEditorGenerate"), "clicked"));
    auto generatorPopup = item("modernQuickEditor")->findChild<QObject*>("modernQuickGenerator");
    QVERIFY(generatorPopup);
    QTRY_VERIFY(generatorPopup->property("opened").toBool());

    // Password mode with upstream's generator: length and classes from the popup
    generatorPopup->setProperty("type", 0);
    generatorPopup->setProperty("length", 32);
    generatorPopup->setProperty("lower", true);
    generatorPopup->setProperty("upper", false);
    generatorPopup->setProperty("numbers", true);
    generatorPopup->setProperty("special", false);
    generatorPopup->setProperty("advanced", false);
    QVERIFY(QMetaObject::invokeMethod(generatorPopup, "regenerate"));
    auto output = item("modernQuickGeneratorOutput");
    QVERIFY(output);
    const auto generated = output->property("text").toString();
    QCOMPARE(generated.length(), 32);
    for (const auto& c : generated) {
        QVERIFY(c.isLower() || c.isDigit());
    }
    auto resultOf = [generatorPopup] {
        const auto value = generatorPopup->property("result");
        return value.canConvert<QJSValue>() ? value.value<QJSValue>().toVariant().toMap() : value.toMap();
    };
    const auto result = resultOf();
    QVERIFY(result.value("valid").toBool());
    QVERIFY(result.value("entropy").toDouble() > 100);
    // The generated password is not reachable outside its input
    for (const auto& value : qmlStringValues(true)) {
        QVERIFY2(!value.contains(generated), "generated password reachable outside its input");
    }

    // No character group: invalid, nothing to use
    generatorPopup->setProperty("lower", false);
    generatorPopup->setProperty("numbers", false);
    QVERIFY(QMetaObject::invokeMethod(generatorPopup, "regenerate"));
    QVERIFY(!resultOf().value("valid").toBool());
    QVERIFY(output->property("text").toString().isEmpty());

    // Passphrase
    generatorPopup->setProperty("type", 1);
    generatorPopup->setProperty("wordCount", 5);
    generatorPopup->setProperty("separator", QStringLiteral("-"));
    QVERIFY(QMetaObject::invokeMethod(generatorPopup, "regenerate"));
    const auto passphrase = output->property("text").toString();
    QCOMPARE(passphrase.split(QLatin1Char('-')).size(), 5);

    // Use copies it into the password input (in C++) and saves the settings
    QVERIFY(QMetaObject::invokeMethod(generatorPopup, "use"));
    QTRY_VERIFY(!generatorPopup->property("opened").toBool());
    QCOMPARE(editorInput("modernQuickEditorPassword")->property("text").toString(), passphrase);
    QCOMPARE(config()->get(Config::PasswordGenerator_Type).toInt(), 1);
    QCOMPARE(config()->get(Config::PasswordGenerator_WordCount).toInt(), 5);
    QCOMPARE(config()->get(Config::PasswordGenerator_Length).toInt(), 32);
    QVERIFY(bridge()->editor()->modified());
    QCOMPARE(entry->password(), oldPassword);
    QVERIFY(saveEditor());
    QCOMPARE(entry->password(), passphrase);
    config()->set(Config::PasswordGenerator_Type, 0);
}

void TestGuiModernUI::testEditorTotpSetup()
{
    openEditor(QStringLiteral("Demo Bank"));
    auto entry = m_dbWidget->currentSelectedEntry();
    const int historyBefore = entry->historyItems().size();
    auto editorItem = item("modernQuickEditor");
    QVERIFY(item("modernQuickEditorTotp"));

    // Set up: the secret is typed into the masked input and read back in C++ on save
    QVERIFY(QMetaObject::invokeMethod(editorItem, "startTotpEdit"));
    auto secret = item("modernQuickEditorTotpSecret");
    QVERIFY(secret);
    QCOMPARE(secret->property("echoMode").toInt(), 2 /* TextInput.Password */);
    QVERIFY(secret->property("inputMethodHints").toInt() & Qt::ImhSensitiveData);
    secret->setProperty("text", QStringLiteral("gezd gnbv gy3t qojq"));
    editorItem->setProperty("totpChanged", true);
    for (const auto name : {"modernQuickEditorTotpType", "modernQuickEditorTotpDigits", "modernQuickEditorTotpStep"}) {
        QVERIFY2(item(name), name);
    }
    item("modernQuickEditorTotpType")->setProperty("value", QStringLiteral("custom"));
    item("modernQuickEditorTotpDigits")->setProperty("value", 8);
    item("modernQuickEditorTotpStep")->setProperty("value", 60);
    QVERIFY(saveEditor());
    QVERIFY(entry->hasTotp());
    QCOMPARE(entry->totpSettings()->key, QStringLiteral("GEZDGNBVGY3TQOJQ"));
    QCOMPARE(entry->totpSettings()->digits, 8u);
    QCOMPARE(entry->totpSettings()->step, 60u);
    // One update, one history item (Entry::setTotp() is not nested in the update)
    QCOMPARE(entry->historyItems().size(), historyBefore + 1);

    // Editing loads the secret into the input only, on demand
    openEditor(QStringLiteral("Demo Bank"));
    editorItem = item("modernQuickEditor");
    QCOMPARE(bridge()->editor()->totpType(), QStringLiteral("custom"));
    QVERIFY(QMetaObject::invokeMethod(editorItem, "startTotpEdit"));
    QCOMPARE(item("modernQuickEditorTotpSecret")->property("text").toString(), QStringLiteral("GEZDGNBVGY3TQOJQ"));
    for (const auto& value : qmlStringValues(true)) {
        QVERIFY2(!value.contains(QStringLiteral("GEZDGNBVGY3TQOJQ")), "TOTP secret reachable outside its input");
    }

    // Invalid Base32 is rejected and nothing changes
    item("modernQuickEditorTotpSecret")->setProperty("text", QStringLiteral("not base32 !"));
    editorItem->setProperty("totpChanged", true);
    QVERIFY(!saveEditor());
    QVERIFY(!bridge()->editor()->error().isEmpty());
    QCOMPARE(entry->totpSettings()->key, QStringLiteral("GEZDGNBVGY3TQOJQ"));

    // Remove (confirmed), applied on save
    MessageBox::setNextAnswer(MessageBox::Delete);
    QVERIFY(QMetaObject::invokeMethod(item("modernQuickEditorTotpRemove"), "clicked"));
    QVERIFY(editorItem->property("totpRemoved").toBool());
    QVERIFY(saveEditor());
    QVERIFY(!entry->hasTotp());
}

void TestGuiModernUI::testEditorSshAgent()
{
    config()->set(Config::SSHAgent_Enabled, true);
    // Never talk to a real agent from the tests
    config()->set(Config::SSHAgent_AuthSockOverride, QDir::temp().filePath("kpxc-test-no-agent.sock"));
    openEditor(QStringLiteral("Demo Bank"));
    auto entry = m_dbWidget->currentSelectedEntry();
    auto editor = bridge()->editor();
    QVERIFY(editor->sshAvailable());
    QVERIFY(!editor->sshAgentRunning());
    QTRY_VERIFY(item("modernQuickEditorSsh")->isVisible());

    // Generate a key into a new attachment (named as the standard editor does)
    const auto name = editor->generateSshKey(QStringLiteral("Ed25519"), 256, QStringLiteral("test@example"));
    QCOMPARE(name, QStringLiteral("id_ed25519"));
    QVERIFY(editor->attachments().size() > 0);
    // The private key is not exposed to QML: only names and sizes
    for (const auto& value : qmlStringValues()) {
        QVERIFY2(!value.contains(QStringLiteral("PRIVATE KEY")), "private key reachable from QML");
    }

    QVariantMap ssh{{"addAtOpen", false},
                    {"removeAtClose", true},
                    {"confirm", true},
                    {"useLifetime", true},
                    {"lifetime", 120},
                    {"type", "attachment"},
                    {"attachment", name},
                    {"file", ""}};
    const auto info = editor->sshKeyInfo(ssh, QString(), nullptr);
    QVERIFY(info.value("publicKey").toString().startsWith(QStringLiteral("ssh-ed25519 ")));
    QCOMPARE(info.value("comment").toString(), QStringLiteral("test@example"));
    QVERIFY(info.value("fingerprint").toString().contains(QStringLiteral("SHA256:")));

    auto form = editorForm();
    form.insert(QStringLiteral("ssh"), ssh);
    QVERIFY(editor->save(form));
    QVERIFY(entry->attachments()->hasKey(name));
    KeeAgentSettings settings;
    QVERIFY(settings.fromEntry(entry));
    QCOMPARE(settings.selectedType(), QStringLiteral("attachment"));
    QCOMPARE(settings.attachmentName(), name);
    QVERIFY(settings.removeAtDatabaseClose());
    QVERIFY(settings.useConfirmConstraintWhenAdding());
    QCOMPARE(settings.lifetimeConstraintDuration(), 120);
    QVERIFY(settings.allowUseOfSshKey());

    // The editor shows the saved settings; untouched default settings do not add the attachment
    openEditor(QStringLiteral("Demo Bank"));
    QCOMPARE(item("modernQuickEditorSshType")->property("value").toString(), QStringLiteral("attachment"));
    QVERIFY(item("modernQuickEditorSshRemoveAtClose")->property("checked").toBool());
    QMetaObject::invokeMethod(item("modernQuickEditorCancel"), "clicked");
    QTRY_VERIFY(!bridge()->editor());

    openEditor(QStringLiteral("Git Hosting"));
    auto other = m_dbWidget->currentSelectedEntry();
    QVERIFY(saveEditor());
    QVERIFY(!other->attachments()->hasKey(QStringLiteral("KeeAgent.settings")));

    config()->set(Config::SSHAgent_Enabled, false);
    config()->set(Config::SSHAgent_AuthSockOverride, QString());
}

void TestGuiModernUI::testEditorColorsAndPluginData()
{
    selectEntry(QStringLiteral("Demo Bank"));
    auto entry = m_dbWidget->currentSelectedEntry();
    entry->customData()->set(QStringLiteral("SyntheticPlugin"), QStringLiteral("synthetic value"));
    openEditor(QStringLiteral("Demo Bank"));
    auto editorItem = item("modernQuickEditor");
    auto editor = bridge()->editor();
    QVERIFY(!editor->uuid().isEmpty());
    QVERIFY(!editor->created().isEmpty());
    bool listed = false;
    for (const auto& data : editor->customData()) {
        listed |= data.toMap().value("key").toString() == QStringLiteral("SyntheticPlugin");
    }
    QVERIFY(listed);

    editorItem->setProperty("fgColor", QStringLiteral("#aa3300"));
    editorItem->setProperty("bgColor", QStringLiteral("#ffeecc"));
    MessageBox::setNextAnswer(MessageBox::Delete);
    editor->removeCustomData(QStringLiteral("SyntheticPlugin"));
    // Removal is pending until save
    QVERIFY(entry->customData()->contains(QStringLiteral("SyntheticPlugin")));
    QVERIFY(saveEditor());
    QCOMPARE(entry->foregroundColor(), QStringLiteral("#aa3300"));
    QCOMPARE(entry->backgroundColor(), QStringLiteral("#ffeecc"));
    QVERIFY(!entry->customData()->contains(QStringLiteral("SyntheticPlugin")));

    // Clearing a color stores none
    openEditor(QStringLiteral("Demo Bank"));
    QCOMPARE(item("modernQuickEditor")->property("fgColor").toString(), QStringLiteral("#aa3300"));
    item("modernQuickEditor")->setProperty("fgColor", QString());
    QVERIFY(saveEditor());
    QVERIFY(entry->foregroundColor().isEmpty());
}

void TestGuiModernUI::testEditorPasskey()
{
    // Synthetic passkey attributes (not a real credential)
    selectEntry(QStringLiteral("Demo Bank"));
    auto entry = m_dbWidget->currentSelectedEntry();
    const auto privateKey = QStringLiteral("-----BEGIN PRIVATE KEY-----\nU1lOVEhFVElD\n-----END PRIVATE KEY-----");
    entry->attributes()->set(EntryAttributes::KPEX_PASSKEY_RELYING_PARTY, QStringLiteral("example.com"));
    entry->attributes()->set(EntryAttributes::KPEX_PASSKEY_USERNAME, QStringLiteral("demo"));
    entry->attributes()->set(EntryAttributes::KPEX_PASSKEY_CREDENTIAL_ID, QStringLiteral("c3ludGhldGlj"));
    entry->attributes()->set(EntryAttributes::KPEX_PASSKEY_PRIVATE_KEY_PEM, privateKey, true);
    QVERIFY(entry->hasPasskey());

    openEditor(QStringLiteral("Demo Bank"));
    auto editor = bridge()->editor();
    QVERIFY(editor->hasPasskey());
    QCOMPARE(editor->passkeyRelyingParty(), QStringLiteral("example.com"));
    QCOMPARE(editor->passkeyUsername(), QStringLiteral("demo"));
    QTRY_VERIFY(item("modernQuickEditorPasskey")->isVisible());
    for (const auto& value : qmlStringValues()) {
        QVERIFY2(!value.contains(QStringLiteral("U1lOVEhFVElD")), "passkey private key reachable from QML");
    }
    // Saving other changes keeps the passkey
    editorInput("modernQuickEditorUsername")->setProperty("text", QStringLiteral("someone"));
    QVERIFY(saveEditor());
    QVERIFY(entry->hasPasskey());
    QCOMPARE(entry->attributes()->value(EntryAttributes::KPEX_PASSKEY_PRIVATE_KEY_PEM), privateKey);

    // Removal is confirmed and applied on save
    openEditor(QStringLiteral("Demo Bank"));
    MessageBox::setNextAnswer(MessageBox::Remove);
    QVERIFY(QMetaObject::invokeMethod(item("modernQuickEditorPasskeyRemove"), "clicked"));
    QVERIFY(!bridge()->editor()->hasPasskey());
    QVERIFY(entry->hasPasskey());
    QVERIFY(saveEditor());
    QVERIFY(!entry->hasPasskey());
}

void TestGuiModernUI::testGroupEditorEdit()
{
    auto group = m_dbWidget->database()->rootGroup()->children().first();
    const auto uuid = group->uuid();
    openGroupEditor(group);
    QVERIFY(!bridge()->groupEditor()->creating());
    QTRY_COMPARE(item("modernQuickGroupEditorName")->property("text").toString(), group->name());
    // The entry details are hidden while editing; the classic editor is not shown
    QVERIFY(!item("modernQuickDetails")->findChild<QQuickItem*>("modernQuickEditor"));

    item("modernQuickGroupEditorName")->setProperty("text", QStringLiteral("Renamed Group"));
    item("modernQuickGroupEditorNotes")->setProperty("text", QStringLiteral("Synthetic notes"));
    item("modernQuickGroupEditorSearch")->setProperty("value", QStringLiteral("2"));
    item("modernQuickGroupEditorCustomSequence")->setProperty("checked", true);
    item("modernQuickGroupEditorSequence")->setProperty("text", QStringLiteral("{PASSWORD}{ENTER}"));
    QVariant saved;
    QVERIFY(QMetaObject::invokeMethod(item("modernQuickGroupEditor"), "save", Q_RETURN_ARG(QVariant, saved)));
    QVERIFY(saved.toBool());
    QTRY_VERIFY(!bridge()->groupEditor());

    QCOMPARE(group->uuid(), uuid);
    QCOMPARE(group->name(), QStringLiteral("Renamed Group"));
    QCOMPARE(group->notes(), QStringLiteral("Synthetic notes"));
    QCOMPARE(group->searchingEnabled(), Group::Disable);
    QCOMPARE(group->defaultAutoTypeSequence(), QStringLiteral("{PASSWORD}{ENTER}"));
    QCOMPARE(m_dbWidget->currentGroup(), group);

    // An empty name is refused
    openGroupEditor(group);
    item("modernQuickGroupEditorName")->setProperty("text", QStringLiteral("   "));
    QVERIFY(QMetaObject::invokeMethod(item("modernQuickGroupEditor"), "save", Q_RETURN_ARG(QVariant, saved)));
    QVERIFY(!saved.toBool());
    QTRY_VERIFY(item("modernQuickGroupEditorError")->isVisible());
    MessageBox::setNextAnswer(MessageBox::Discard);
    bridge()->groupEditor()->setModified(true);
    bridge()->groupEditor()->cancel();
    QTRY_VERIFY(!bridge()->groupEditor());
    QCOMPARE(group->name(), QStringLiteral("Renamed Group"));
}

void TestGuiModernUI::testGroupEditorPropertiesAndPluginData()
{
    auto group = m_dbWidget->database()->rootGroup()->children().first();
    group->customData()->set(QStringLiteral("SyntheticPlugin"), QStringLiteral("synthetic value"));
    openGroupEditor(group);
    auto editor = bridge()->groupEditor();
    QCOMPARE(editor->uuid(), Tools::uuidToHex(group->uuid()));
    QVERIFY(!editor->created().isEmpty());
    QTRY_VERIFY(item("modernQuickGroupEditorPluginData"));
    // KeeShare is not part of this build: no link to the standard editor
    QCOMPARE(item("modernQuickGroupEditorMore")->isVisible(), editor->keeShareAvailable());

    MessageBox::setNextAnswer(MessageBox::Delete);
    editor->removeCustomData(QStringLiteral("SyntheticPlugin"));
    QVERIFY(group->customData()->contains(QStringLiteral("SyntheticPlugin")));
    QVariant saved;
    QVERIFY(QMetaObject::invokeMethod(item("modernQuickGroupEditor"), "save", Q_RETURN_ARG(QVariant, saved)));
    QVERIFY(saved.toBool());
    QVERIFY(!group->customData()->contains(QStringLiteral("SyntheticPlugin")));
}

void TestGuiModernUI::testGroupEditorCreate()
{
    auto parent = m_dbWidget->database()->rootGroup();
    m_dbWidget->groupView()->setCurrentGroup(parent);
    const int count = parent->children().size();
    m_dbWidget->createGroup();
    QTRY_VERIFY(bridge()->groupEditor());
    QVERIFY(bridge()->groupEditor()->creating());
    QTRY_VERIFY(item("modernQuickGroupEditor"));
    QCOMPARE(m_dbWidget->currentMode(), DatabaseWidget::Mode::ViewMode);
    QCOMPARE(parent->children().size(), count); // nothing is added before Save

    item("modernQuickGroupEditorName")->setProperty("text", QStringLiteral("Synthetic Group"));
    QVariant saved;
    QVERIFY(QMetaObject::invokeMethod(item("modernQuickGroupEditor"), "save", Q_RETURN_ARG(QVariant, saved)));
    QVERIFY(saved.toBool());
    QTRY_VERIFY(!bridge()->groupEditor());
    QCOMPARE(parent->children().size(), count + 1);
    auto created = parent->children().last();
    QCOMPARE(created->name(), QStringLiteral("Synthetic Group"));
    QVERIFY(!created->uuid().isNull());
    QTRY_COMPARE(m_dbWidget->currentGroup(), created);

    // Cancelling a new group adds nothing
    m_dbWidget->createGroup();
    QTRY_VERIFY(bridge()->groupEditor());
    QMetaObject::invokeMethod(item("modernQuickGroupEditorCancel"), "clicked");
    QTRY_VERIFY(!bridge()->groupEditor());
    QCOMPARE(parent->children().size(), count + 1);
}

void TestGuiModernUI::testGroupEditorCloneCancel()
{
    auto group = m_dbWidget->database()->rootGroup()->children().first();
    auto parent = group->parentGroup();
    m_dbWidget->groupView()->setCurrentGroup(group);
    const int count = parent->children().size();
    m_dbWidget->cloneGroup();
    QTRY_VERIFY(bridge()->groupEditor());
    QVERIFY(bridge()->groupEditor()->creating());
    auto clone = bridge()->groupEditor()->group();
    QVERIFY(clone && clone != group);
    QCOMPARE(parent->children().size(), count + 1);
    QTRY_VERIFY(item("modernQuickGroupEditorName")->property("text").toString().contains(group->name()));

    // Cancel removes the clone again
    QPointer<Group> guard(clone);
    QMetaObject::invokeMethod(item("modernQuickGroupEditorCancel"), "clicked");
    QTRY_VERIFY(!bridge()->groupEditor());
    QTRY_VERIFY(!guard);
    QCOMPARE(parent->children().size(), count);
}

void TestGuiModernUI::testSidebarGroupIconRefresh()
{
    auto group = m_dbWidget->database()->rootGroup()->children().first();
    const auto uuid = group->uuidToHex();
    // The sidebar image of the group (its source holds the group's uuid)
    std::function<QString(QQuickItem*)> sourceOf = [&](QQuickItem* from) -> QString {
        const auto source = from->property("source").toUrl().toString();
        if (from->inherits("QQuickImage") && source.contains(QStringLiteral("group/")) && source.contains(uuid)) {
            return source;
        }
        for (auto child : from->childItems()) {
            const auto found = sourceOf(child);
            if (!found.isEmpty()) {
                return found;
            }
        }
        return {};
    };
    const auto before = sourceOf(quickView()->rootItem());
    QVERIFY(!before.isEmpty());

    // Changed in the QML group editor and saved: the sidebar requests the new icon
    openGroupEditor(group);
    auto editorItem = item("modernQuickGroupEditor");
    editorItem->setProperty("iconNumber", 2);
    editorItem->setProperty("iconUuid", QString());
    QVariant saved;
    QVERIFY(QMetaObject::invokeMethod(editorItem, "save", Q_RETURN_ARG(QVariant, saved)));
    QVERIFY(saved.toBool());
    QCOMPARE(group->iconNumber(), 2);
    QTRY_VERIFY(sourceOf(quickView()->rootItem()) != before);
}

void TestGuiModernUI::testGroupEditorIconToChildren()
{
    Group* group = nullptr;
    for (auto child : m_dbWidget->database()->rootGroup()->children()) {
        if (!child->entries().isEmpty() && child != m_dbWidget->database()->metadata()->recycleBin()) {
            group = child;
            break;
        }
    }
    QVERIFY(group);
    openGroupEditor(group);
    auto editorItem = item("modernQuickGroupEditor");
    editorItem->setProperty("iconNumber", 7);
    editorItem->setProperty("iconUuid", QString());
    editorItem->setProperty("applyIconTo", QStringLiteral("entries"));
    QVariant saved;
    QVERIFY(QMetaObject::invokeMethod(editorItem, "save", Q_RETURN_ARG(QVariant, saved)));
    QVERIFY(saved.toBool());
    QTRY_VERIFY(!bridge()->groupEditor());
    QCOMPARE(group->iconNumber(), 7);
    for (auto entry : group->entries()) {
        QCOMPARE(entry->iconNumber(), 7);
    }
}

void TestGuiModernUI::testTopBarActionsAndSearch()
{
    // The toolbar holds the QML top bar (and the existing SearchWidget, with no size)
    auto toolBar = m_mainWindow->findChild<QToolBar*>(QStringLiteral("toolBar"));
    QVERIFY(toolBar);
    auto panel = toolBar->findChild<ModernUI::QuickPanel*>(QStringLiteral("modernQuickTopBar"));
    QVERIFY(panel);
    QVERIFY(panel->rootItem());
    auto chrome = toolBar->findChild<ModernUI::QuickChrome*>();
    QVERIFY(chrome);
    const auto actions = chrome->actions();
    QVERIFY(actions.value(QStringLiteral("actionEntryNew")).toMap().value("enabled").toBool());
    QVERIFY(actions.value(QStringLiteral("actionLockDatabaseToolbar")).toMap().value("enabled").toBool());
    QVERIFY(chrome->searchEnabled());
    // The toolbar only holds the tab strip: the search and New Entry are in the entry list of the view
    QVERIFY(item("modernQuickNewEntry"));

    // New Entry triggers the existing action, which opens the QML editor
    chrome->trigger(QStringLiteral("actionEntryNew"));
    QTRY_VERIFY(bridge()->editor());
    QVERIFY(bridge()->editor()->creating());
    QMetaObject::invokeMethod(item("modernQuickEditorCancel"), "clicked");
    QTRY_VERIFY(!bridge()->editor());

    // Typing in the QML field searches through the existing SearchWidget
    auto searchInput = item("modernQuickSearch");
    QVERIFY(searchInput);
    chrome->setSearchText(QStringLiteral("Demo Bank"));
    QTRY_VERIFY(m_dbWidget->isSearchActive());
    QTRY_COMPARE(bridge()->entryModel()->rowCount(), 1);
    // Escape is handled by SearchWidget: the search is cleared and the field follows
    chrome->searchKey(Qt::Key_Escape, Qt::NoModifier);
    QTRY_VERIFY(!m_dbWidget->isSearchActive());
    QTRY_COMPARE(searchInput->property("text").toString(), QString());

    // Focusing the search (Cmd+F) moves focus to the QML field. Focus events need an active window, which a
    // busy desktop may refuse to the test (as for testgui); the check is skipped then.
    m_mainWindow->activateWindow();
    if (QTest::qWaitForWindowActive(m_mainWindow.data(), 2000)) {
        QSignalSpy focusSpy(chrome, &ModernUI::QuickChrome::focusSearchRequested);
        m_mainWindow->findChild<SearchWidget*>()->focusSearch();
        QTRY_VERIFY(focusSpy.count() > 0);
        QTRY_VERIFY(searchInput->hasActiveFocus());
    } else {
        qWarning("main window not active: search focus check skipped");
    }

    // Locking disables the search and the database actions
    chrome->trigger(QStringLiteral("actionLockDatabaseToolbar"));
    QTRY_VERIFY(m_dbWidget->isLocked());
    QTRY_VERIFY(!chrome->searchEnabled());
    QVERIFY(!chrome->actions().value(QStringLiteral("actionEntryNew")).toMap().value("enabled").toBool());
}

void TestGuiModernUI::testTopBarTabs()
{
    auto chrome = m_mainWindow->findChild<ModernUI::QuickChrome*>();
    QVERIFY(chrome);
    QCOMPARE(chrome->tabs().size(), 1);
    // The Widgets tab bar stays hidden; the top bar shows the tabs from two databases on
    TemporaryFile second;
    QVERIFY(second.copyFromFile(QDir(KEEPASSX_TEST_DATA_DIR).absoluteFilePath("ModernUIDemo.kdbx")));
    m_mainWindow->openDatabase(second.fileName(), QStringLiteral("a"));
    QTRY_COMPARE(m_tabWidget->count(), 2);
    QTRY_COMPARE(chrome->tabs().size(), 2);
    QTRY_VERIFY(!m_tabWidget->tabBar()->isVisible());
    QCOMPARE(chrome->currentTab(), 1);
    chrome->selectTab(0);
    QCOMPARE(m_tabWidget->currentIndex(), 0);
    QTRY_COMPARE(chrome->currentTab(), 0);
    chrome->closeTab(1);
    QTRY_COMPARE(m_tabWidget->count(), 1);
    QTRY_COMPARE(chrome->tabs().size(), 1);
}

void TestGuiModernUI::testDatabasesAsMenuOrTabs()
{
    auto chrome = m_mainWindow->findChild<ModernUI::QuickChrome*>();
    QVERIFY(chrome);
    auto toolBar = m_mainWindow->findChild<QToolBar*>(QStringLiteral("toolBar"));
    QVERIFY(toolBar);
    QCOMPARE(ModernUI::QuickChrome::shared(), chrome);

    // By default the open databases are a menu at the top of the sidebar, and the toolbar has no height
    chrome->setDatabaseTabs(false);
    QVERIFY(!chrome->databaseTabs());
    QTRY_COMPARE(toolBar->height(), 0);
    auto switcher = item("modernQuickSwitcherButton");
    QVERIFY(switcher);
    QTRY_COMPARE(item("modernQuickSwitcherName")->property("text").toString(),
                 chrome->tabs().at(chrome->currentTab()).toMap().value("title").toString());

    // As tabs: the strip takes the toolbar
    chrome->setDatabaseTabs(true);
    QTRY_VERIFY(toolBar->height() > 0);
    chrome->setDatabaseTabs(false);
    QTRY_COMPARE(toolBar->height(), 0);

    // Only a path of the recent list can be opened from the menu
    const int tabs = m_tabWidget->count();
    chrome->openRecent(QStringLiteral("/nonexistent/not-in-the-list.kdbx"));
    QCOMPARE(m_tabWidget->count(), tabs);
}

void TestGuiModernUI::testFavoritesAndSort()
{
    QVERIFY(bridge()->entryModel()->rowCount() > 0);
    bridge()->selectEntry(0);
    auto entry = m_dbWidget->currentSelectedEntry();
    QVERIFY(entry);
    const auto tag = ModernUI::QuickBridge::favoriteTag();
    QVERIFY(!entry->tagList().contains(tag));
    QVERIFY(!bridge()->entryFavorite());

    // The star adds an ordinary tag to the entry
    QVERIFY(QMetaObject::invokeMethod(item("modernQuickFavorite"), "clicked"));
    QTRY_VERIFY(entry->tagList().contains(tag));
    QVERIFY(bridge()->entryFavorite());
    // ...which is shown as the star, not among the entry's tags
    QVERIFY(!bridge()->entryTags().contains(tag));

    // Favorites in the sidebar lists the entries with that tag
    bridge()->showFavorites();
    QTRY_VERIFY(bridge()->favoritesActive());
    QTRY_COMPARE(bridge()->entryModel()->rowCount(), 1);

    bridge()->selectEntry(0);
    bridge()->toggleFavorite();
    QTRY_VERIFY(!entry->tagList().contains(tag));
    bridge()->showAllEntries();
    QTRY_VERIFY(bridge()->allEntriesActive());

    // The order of the list is the order of the existing entry view
    bridge()->setSort(QStringLiteral("title"), true);
    QTRY_COMPARE(bridge()->sortKey(), QStringLiteral("title"));
    QVERIFY(bridge()->sortDescending());
    bridge()->setSort(QStringLiteral("title"), false);
    QTRY_VERIFY(!bridge()->sortDescending());
    // An unknown key changes nothing
    bridge()->setSort(QStringLiteral("password"), false);
    QCOMPARE(bridge()->sortKey(), QStringLiteral("title"));
}

void TestGuiModernUI::testNewDatabaseWizardIsCovered()
{
    // The wizard the tab widget creates for "New database" gets the Modern page over it when it is shown
    QScopedPointer<NewDatabaseWizard> wizard(new NewDatabaseWizard(m_tabWidget));
    wizard->show();
    QPointer<ModernUI::QuickNewDatabase> session = wizard->findChild<ModernUI::QuickNewDatabase*>();
    QVERIFY(session);
    auto panel = wizard->findChild<QWidget*>(QStringLiteral("modernQuickNewDatabase"));
    QVERIFY(panel);
    QTRY_VERIFY(panel->isVisible());
    QCOMPARE(panel->size(), wizard->size());
    QCOMPARE(session->step(), 0);
    QVERIFY(!session->initial().value(QStringLiteral("name")).toString().isEmpty());

    // Each step goes through the standard page: its widgets get the values and the wizard goes on
    QVERIFY(session->next({{QStringLiteral("name"), QStringLiteral("Synthetic")},
                           {QStringLiteral("description"), QStringLiteral("Made by a test")}}));
    QCOMPARE(session->step(), 1);
    QCOMPARE(wizard->findChild<QLineEdit*>(QStringLiteral("databaseName"))->text(), QStringLiteral("Synthetic"));
    // The encryption step mirrors the standard page, which holds the values
    QVERIFY(!session->encryption().value(QStringLiteral("advanced")).toBool());
    session->setAdvanced(true);
    QVERIFY(session->encryption().value(QStringLiteral("advanced")).toBool());
    QVERIFY(!session->encryption().value(QStringLiteral("kdfs")).toStringList().isEmpty());
    session->setFormat(true);
    QVERIFY(session->encryption().value(QStringLiteral("kdbx3")).toBool());
    // KDBX 3 only has AES-KDF: no memory, no parallelism
    QVERIFY(!session->encryption().value(QStringLiteral("argon2")).toBool());
    session->setFormat(false);
    session->setAdvanced(false);
    QVERIFY(session->next({{QStringLiteral("decryptionTime"), 100}}));
    QCOMPARE(session->step(), 2);

    // The standard wizard takes over where the page does not go (key files, hardware keys)
    session->useStandard({});
    QVERIFY(!panel->isVisible());
    QVERIFY(!session->next({}));

    session->cancel();
    QTRY_VERIFY(!wizard->isVisible());
}

void TestGuiModernUI::testRootGroupHasItsOwnRow()
{
    // The tree starts at the groups inside the root group; the root group itself is the row above it
    const auto root = bridge()->rootGroupIndex();
    QVERIFY(root.isValid());
    QCOMPARE(bridge()->rootGroupName(), m_dbWidget->database()->rootGroup()->name());
    // No row of the list is the root group; its groups are the first level
    auto list = bridge()->groupList();
    QVERIFY(list);
    const auto roles = list->roleNames();
    QCOMPARE(list->rowCount() > 0, bridge()->groupModel()->rowCount(root) > 0);
    for (int row = 0; row < list->rowCount(); ++row) {
        const auto groupIndex = list->index(row, 0).data(roles.key("groupIndex")).toModelIndex();
        QVERIFY(groupIndex.isValid());
        QVERIFY(groupIndex != root);
        if (list->index(row, 0).data(roles.key("depth")).toInt() == 0) {
            QCOMPARE(groupIndex.parent(), root);
        }
    }
    QVERIFY(item("modernQuickGroups"));
    QCOMPARE(item("modernQuickRootGroup")->property("text").toString(), m_dbWidget->database()->rootGroup()->name());

    QVERIFY(QMetaObject::invokeMethod(item("modernQuickRootGroup"), "clicked"));
    QTRY_VERIFY(bridge()->rootGroupSelected());
    QCOMPARE(m_dbWidget->currentGroup(), m_dbWidget->database()->rootGroup());
}

void TestGuiModernUI::testGroupListsItsSubgroups()
{
    auto chrome = m_mainWindow->findChild<ModernUI::QuickChrome*>();
    QVERIFY(chrome);
    auto db = m_dbWidget->database();
    // A group with one entry of its own and one in a subgroup
    auto parent = new Group();
    parent->setUuid(QUuid::createUuid());
    parent->setName(QStringLiteral("Synthetic parent"));
    parent->setParent(db->rootGroup());
    auto child = new Group();
    child->setUuid(QUuid::createUuid());
    child->setName(QStringLiteral("Synthetic child"));
    child->setParent(parent);
    auto own = new Entry();
    own->setUuid(QUuid::createUuid());
    own->setTitle(QStringLiteral("Own entry"));
    own->setGroup(parent);
    auto nested = new Entry();
    nested->setUuid(QUuid::createUuid());
    nested->setTitle(QStringLiteral("Nested entry"));
    nested->setGroup(child);

    bridge()->setSort(QStringLiteral("title"), false);
    chrome->setIncludeSubgroups(true);
    m_dbWidget->findChild<GroupView*>()->setCurrentGroup(parent);
    QTRY_COMPARE(bridge()->entryModel()->rowCount(), 2);
    QVERIFY(!m_dbWidget->isSearchActive());
    // The row of the nested entry names its group; the other one does not
    auto model = bridge()->entryModel();
    const int subgroupRole = model->roleNames().key("subgroup");
    const int titleRole = model->roleNames().key("title");
    for (int row = 0; row < 2; ++row) {
        const auto index = model->index(row, 0);
        const bool isNested = index.data(titleRole).toString() == QStringLiteral("Nested entry");
        QCOMPARE(index.data(subgroupRole).toString(), isNested ? QStringLiteral("Synthetic child") : QString());
    }

    // An entry added to the subgroup shows up; the option off gives the group's own entries
    auto another = new Entry();
    another->setUuid(QUuid::createUuid());
    another->setTitle(QStringLiteral("Another nested entry"));
    another->setGroup(child);
    QTRY_COMPARE(bridge()->entryModel()->rowCount(), 3);
    chrome->setIncludeSubgroups(false);
    QTRY_COMPARE(bridge()->entryModel()->rowCount(), 1);
    chrome->setIncludeSubgroups(true);
    QTRY_COMPARE(bridge()->entryModel()->rowCount(), 3);

    // The subgroup itself, and the root group, list their own entries only
    m_dbWidget->findChild<GroupView*>()->setCurrentGroup(child);
    QTRY_COMPARE(bridge()->entryModel()->rowCount(), 2);
    bridge()->selectRootGroup();
    QTRY_COMPARE(bridge()->entryModel()->rowCount(), db->rootGroup()->entries().size());
}

void TestGuiModernUI::testStandaloneGenerator()
{
    auto chrome = m_mainWindow->findChild<ModernUI::QuickChrome*>();
    QVERIFY(chrome);
    chrome->trigger(QStringLiteral("actionPasswordGenerator"));
    QPointer<ModernUI::QuickGeneratorDialog> dialog = m_mainWindow->findChild<ModernUI::QuickGeneratorDialog*>();
    QVERIFY(dialog);
    QTRY_VERIFY(dialog->isVisible());
    auto panel = dialog->findChild<ModernUI::QuickPanel*>();
    QVERIFY(panel && panel->rootItem());
    QTRY_VERIFY(!findItem(panel->rootItem(), QStringLiteral("modernQuickGeneratorOutput"))
                     ->property("text")
                     .toString()
                     .isEmpty());
    // No target input: no "Use password" button
    QVERIFY(!findItem(panel->rootItem(), QStringLiteral("modernQuickGeneratorUse"))->isVisible());
    // A second request raises the same window
    chrome->trigger(QStringLiteral("actionPasswordGenerator"));
    QCOMPARE(m_mainWindow->findChildren<ModernUI::QuickGeneratorDialog*>().size(), 1);
    dialog->close();
    QTRY_VERIFY(!dialog);
    // Give the main window back its activation for the keyboard tests that follow
    m_mainWindow->activateWindow();
    Q_UNUSED(QTest::qWaitForWindowActive(m_mainWindow.data(), 2000));
}

void TestGuiModernUI::testMenuActionsOpenQuickPages()
{
    auto settingsAction = m_mainWindow->findChild<QAction*>(QStringLiteral("actionSettings"));
    auto generatorAction = m_mainWindow->findChild<QAction*>(QStringLiteral("actionPasswordGenerator"));
    QVERIFY(settingsAction && generatorAction);
    auto stack = m_mainWindow->findChild<QStackedWidget*>(QStringLiteral("stackedWidget"));
    QVERIFY(stack);
    const auto databases = stack->currentWidget();

    // Preferences opens the QML settings page, not the standard one
    settingsAction->trigger();
    QTRY_COMPARE(bridge()->page(), QStringLiteral("settings"));
    QVERIFY(!settingsAction->isChecked());
    QCOMPARE(stack->currentWidget(), databases);
    bridge()->closePage();

    // Tools > Password Generator opens the QML generator window
    generatorAction->trigger();
    QPointer<ModernUI::QuickGeneratorDialog> dialog = m_mainWindow->findChild<ModernUI::QuickGeneratorDialog*>();
    QVERIFY(dialog);
    QTRY_VERIFY(dialog->isVisible());
    QVERIFY(!generatorAction->isChecked());
    QCOMPARE(stack->currentWidget(), databases);
    dialog->close();
    QTRY_VERIFY(!dialog);

    // With the database locked there is no QML page to show: the standard settings open
    m_dbWidget->database()->markAsClean();
    m_dbWidget->lock();
    QTRY_VERIFY(m_dbWidget->isLocked());
    settingsAction->trigger();
    QVERIFY(settingsAction->isChecked());
    QVERIFY(stack->currentWidget() != databases);
    settingsAction->trigger();
    QTRY_VERIFY(!settingsAction->isChecked());
    m_mainWindow->activateWindow();
    Q_UNUSED(QTest::qWaitForWindowActive(m_mainWindow.data(), 2000));
}

void TestGuiModernUI::testReports()
{
    QCOMPARE(bridge()->page(), QString());
    bridge()->openReports();
    QCOMPARE(bridge()->page(), QStringLiteral("reports"));
    auto reports = bridge()->reports();
    QVERIFY(reports);
    QTRY_VERIFY(item("modernQuickReports"));

    // Statistics are DatabaseStats, as in the Widgets report
    const DatabaseStats stats(m_dbWidget->database());
    bool foundEntries = false;
    for (const auto& value : reports->statistics()) {
        const auto row = value.toMap();
        if (row.value("name").toString() == QStringLiteral("Number of entries")) {
            QCOMPARE(row.value("value").toString(), QString::number(stats.entryCount));
            foundEntries = true;
        }
    }
    QVERIFY(foundEntries);

    // Health rows carry scores and reasons, never a password
    QVERIFY(!reports->health().isEmpty());
    QStringList passwords;
    for (auto entry : m_dbWidget->database()->rootGroup()->entriesRecursive()) {
        if (entry->password().size() > 2) {
            passwords << entry->password();
        }
    }
    QVERIFY(!passwords.isEmpty());
    for (const auto& value : reports->health()) {
        const auto row = value.toMap();
        QVERIFY(!row.contains("password"));
        for (auto it = row.cbegin(); it != row.cend(); ++it) {
            for (const auto& password : passwords) {
                QVERIFY2(!it.value().toString().contains(password), qPrintable(it.key()));
            }
        }
    }

    // Exclude from reports: the row goes away unless excluded entries are shown
    const int before = reports->health().size();
    const auto title = reports->health().first().toMap().value("title").toString();
    reports->setExcluded(QStringLiteral("health"), 0, true);
    QCOMPARE(reports->health().size(), before - 1);
    QVERIFY(reports->anyExcluded());
    reports->setShowExcluded(true);
    QCOMPARE(reports->health().size(), before);
    int excludedRow = -1;
    for (int i = 0; i < reports->health().size(); ++i) {
        if (reports->health().at(i).toMap().value("title").toString() == title) {
            excludedRow = i;
        }
    }
    QVERIFY(excludedRow >= 0);
    QVERIFY(reports->excluded(QStringLiteral("health"), excludedRow));
    reports->setExcluded(QStringLiteral("health"), excludedRow, false);
    QVERIFY(!reports->excluded(QStringLiteral("health"), excludedRow));

    // The page switches tabs in QML
    auto page = item("modernQuickReports");
    page->setProperty("tab", QStringLiteral("statistics"));
    QTRY_VERIFY(item("modernQuickReportsStatistics")->isVisible());
    page->setProperty("tab", QStringLiteral("health"));

    // Editing a row closes the page and opens the Qt Quick editor
    reports->edit(QStringLiteral("health"), 0);
    QTRY_VERIFY(bridge()->editor());
    QCOMPARE(bridge()->page(), QString());
    QVERIFY(!bridge()->reports());
    QCOMPARE(bridge()->editor()->title(), title);
    QMetaObject::invokeMethod(item("modernQuickEditorCancel"), "clicked");
    QTRY_VERIFY(!bridge()->editor());

    // Navigation and locking leave the page
    bridge()->openReports();
    bridge()->showAllEntries();
    QCOMPARE(bridge()->page(), QString());
    bridge()->openReports();
    QTRY_VERIFY(item("modernQuickReports"));
    m_dbWidget->database()->markAsClean();
    m_dbWidget->lock();
    QTRY_VERIFY(m_dbWidget->isLocked());
    QCOMPARE(bridge()->page(), QString());
    QVERIFY(!bridge()->reports());
}

void TestGuiModernUI::testDatabaseSettings()
{
    auto db = m_dbWidget->database();
    auto meta = db->metadata();
    bridge()->openDatabaseSettings();
    QCOMPARE(bridge()->page(), QStringLiteral("databaseSettings"));
    auto settings = bridge()->databaseSettings();
    QVERIFY(settings);
    QTRY_VERIFY(item("modernQuickDatabaseSettings"));
    QCOMPARE(item("modernQuickDatabaseSettingsName")->property("text").toString(), meta->name());

    // Give one entry more history than the new limit
    auto entry = db->rootGroup()->entriesRecursive().first();
    for (int i = 0; i < 4; ++i) {
        entry->beginUpdate();
        entry->setNotes(QStringLiteral("history %1").arg(i));
        entry->endUpdate();
    }
    QVERIFY(entry->historyItems().size() >= 4);

    item("modernQuickDatabaseSettingsName")->setProperty("text", QStringLiteral("Renamed Vault"));
    item("modernQuickDatabaseSettingsDescription")->setProperty("text", QStringLiteral("Synthetic test data"));
    item("modernQuickDatabaseSettingsUsername")->setProperty("text", QStringLiteral("demo"));
    item("modernQuickDatabaseSettingsPublicName")->setProperty("text", QStringLiteral("Demo"));
    item("modernQuickDatabaseSettings")->setProperty("publicColor", QStringLiteral("#2a7ab0"));
    item("modernQuickDatabaseSettings")->setProperty("publicIcon", 3);
    item("modernQuickDatabaseSettingsCompression")->setProperty("checked", false);
    item("modernQuickDatabaseSettingsHistoryItems")->setProperty("checked", true);
    item("modernQuickDatabaseSettingsHistoryItemsValue")->setProperty("value", 2);
    item("modernQuickDatabaseSettingsAutosave")->setProperty("checked", true);
    item("modernQuickDatabaseSettingsAutosaveDelay")->setProperty("value", 7);
    QMetaObject::invokeMethod(item("modernQuickDatabaseSettingsSave"), "clicked");
    QTRY_COMPARE(bridge()->page(), QString());

    QCOMPARE(meta->name(), QStringLiteral("Renamed Vault"));
    QCOMPARE(meta->description(), QStringLiteral("Synthetic test data"));
    QCOMPARE(meta->defaultUserName(), QStringLiteral("demo"));
    QCOMPARE(db->publicName(), QStringLiteral("Demo"));
    QCOMPARE(db->publicColor(), QStringLiteral("#2a7ab0"));
    QCOMPARE(db->publicIcon(), 3);
    QCOMPARE(db->compressionAlgorithm(), Database::CompressionNone);
    QCOMPARE(meta->historyMaxItems(), 2);
    QCOMPARE(entry->historyItems().size(), 2);
    QCOMPARE(meta->autosaveDelayMin(), 7);

    // Turning off a non-empty recycle bin asks; "No" keeps it as an ordinary group
    m_dbWidget->deleteEntries({db->rootGroup()->entriesRecursive().last()}, false);
    QVERIFY(meta->recycleBin() && !meta->recycleBin()->isEmpty());
    QPointer<Group> bin = meta->recycleBin();
    bridge()->openDatabaseSettings();
    QTRY_VERIFY(item("modernQuickDatabaseSettings"));
    QCOMPARE(item("modernQuickDatabaseSettingsName")->property("text").toString(), QStringLiteral("Renamed Vault"));
    QVERIFY(!item("modernQuickDatabaseSettingsCompression")->property("checked").toBool());
    item("modernQuickDatabaseSettingsRecycleBin")->setProperty("checked", false);
    MessageBox::setNextAnswer(MessageBox::No);
    QMetaObject::invokeMethod(item("modernQuickDatabaseSettingsSave"), "clicked");
    QTRY_COMPARE(bridge()->page(), QString());
    QVERIFY(!meta->recycleBinEnabled());
    QVERIFY(bin);
    QVERIFY(bin->name().endsWith(QStringLiteral(" (old)")));

    // Custom icons: purge removes only unused ones
    QImage image(16, 16, QImage::Format_ARGB32);
    image.fill(Qt::red);
    const auto used = QUuid::createUuid();
    const auto unused = QUuid::createUuid();
    meta->addCustomIcon(used, Icons::saveToBytes(image));
    image.fill(Qt::blue);
    meta->addCustomIcon(unused, Icons::saveToBytes(image));
    entry->setIcon(used);
    bridge()->openDatabaseSettings();
    settings = bridge()->databaseSettings();
    QCOMPARE(settings->customIcons().size(), meta->customIconsOrder().size());
    MessageBox::setNextAnswer(MessageBox::Ok);
    settings->purgeUnusedCustomIcons();
    QVERIFY(meta->hasCustomIcon(used));
    QVERIFY(!meta->hasCustomIcon(unused));
    // Deleting an icon in use asks, then resets the entry to the default icon
    MessageBox::setNextAnswer(MessageBox::Delete);
    settings->removeCustomIcons({Tools::uuidToHex(used)});
    QVERIFY(!meta->hasCustomIcon(used));
    QVERIFY(entry->iconUuid().isNull());

    // Remote Sync, Browser Integration and KeeShare stay in the standard page
    settings->openStandard();
    QCOMPARE(bridge()->page(), QString());
    QTRY_COMPARE(m_dbWidget->currentMode(), DatabaseWidget::Mode::DatabaseSettingsMode);
    m_dbWidget->switchToMainView();
    QTRY_COMPARE(m_dbWidget->currentMode(), DatabaseWidget::Mode::ViewMode);
}

void TestGuiModernUI::openSecuritySettings()
{
    bridge()->openDatabaseSettings();
    QTRY_VERIFY(item("modernQuickDatabaseSettings"));
    item("modernQuickDatabaseSettings")->setProperty("tab", QStringLiteral("security"));
    QTRY_VERIFY(item("modernQuickDatabaseSecurity")->isVisible());
}

bool TestGuiModernUI::saveDatabaseSettings()
{
    QMetaObject::invokeMethod(item("modernQuickDatabaseSettingsSave"), "clicked");
    QApplication::processEvents();
    return bridge()->page().isEmpty();
}

// Answers the next QMessageBox that the standard pages build themselves (not through MessageBox); the text of
// the answered box is stored in the returned string
QSharedPointer<QString> TestGuiModernUI::answerMessageBox(QMessageBox::ButtonRole role)
{
    auto answered = QSharedPointer<QString>::create();
    auto timer = new QTimer();
    timer->setInterval(20);
    QObject::connect(timer, &QTimer::timeout, timer, [timer, role, answered] {
        auto box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
        if (!box) {
            return;
        }
        for (auto button : box->buttons()) {
            if (box->buttonRole(button) == role) {
                timer->stop();
                timer->deleteLater();
                // The text: message boxes on macOS have no title
                *answered = box->text();
                button->click();
                return;
            }
        }
    });
    // Never left behind for a later test
    QTimer::singleShot(5000, timer, [timer] { timer->deleteLater(); });
    timer->start();
    return answered;
}

void TestGuiModernUI::testDatabaseCredentials()
{
    auto db = m_dbWidget->database();
    const auto oldKey = db->key();
    const QString password = QStringLiteral("Synthetic-correct-horse-battery-staple-42");

    openSecuritySettings();
    auto security = bridge()->databaseSettings()->security();
    QVERIFY(security);
    // The demo database has a password and nothing else
    QVERIFY(item("modernQuickSecuritySet_password")->isVisible());
    QVERIFY(item("modernQuickSecurityAdditional")->isVisible());

    QMetaObject::invokeMethod(item("modernQuickSecurityChange_password"), "clicked");
    auto passwordInput = item("modernQuickSecurityPassword");
    auto repeatInput = item("modernQuickSecurityRepeat");
    QTRY_VERIFY(passwordInput->isVisible());
    passwordInput->setProperty("text", password);
    repeatInput->setProperty("text", QStringLiteral("something else"));
    QVERIFY(!security->secretsMatch(passwordInput, repeatInput));
    QVERIFY(security->passwordQuality(passwordInput) >= 3);

    // The password only lives in its input
    QVERIFY(!qmlStringValues(true).contains(password));

    // Not matching: the standard error, nothing changes, the page stays on the Security tab
    MessageBox::setNextAnswer(MessageBox::Ok);
    QVERIFY(!saveDatabaseSettings());
    QCOMPARE(db->key(), oldKey);
    QCOMPARE(item("modernQuickDatabaseSettings")->property("tab").toString(), QStringLiteral("security"));

    // The generator fills both inputs from C++
    security->copySecret(passwordInput, repeatInput);
    QVERIFY(security->secretsMatch(passwordInput, repeatInput));

    // Add a key file created like the standard page does
    QTemporaryDir keyDir;
    QVERIFY(keyDir.isValid());
    const auto keyFilePath = keyDir.filePath(QStringLiteral("synthetic.keyx"));
    QVERIFY(FileKey::create(keyFilePath));
    QMetaObject::invokeMethod(item("modernQuickSecurityAdditional"), "clicked");
    QTRY_VERIFY(item("modernQuickSecurityAdd_keyFile")->isVisible());
    QMetaObject::invokeMethod(item("modernQuickSecurityAdd_keyFile"), "clicked");
    item("modernQuickDatabaseSecurity")->setProperty("keyFilePath", keyFilePath);

    QVERIFY(saveDatabaseSettings());
    QVERIFY(db->key() != oldKey);
    QCOMPARE(db->key()->keys().size(), 2);
    QVERIFY(db->isModified());

    // Round trip: save, lock, open the file with the new key; the old one no longer opens it
    QString error;
    QVERIFY2(db->save(Database::Atomic, {}, &error), qPrintable(error));
    m_dbWidget->lock();
    QTRY_VERIFY(m_dbWidget->isLocked());

    auto newKey = QSharedPointer<CompositeKey>::create();
    newKey->addKey(QSharedPointer<PasswordKey>::create(password));
    auto fileKey = QSharedPointer<FileKey>::create();
    QVERIFY(fileKey->load(keyFilePath));
    newKey->addKey(fileKey);
    auto reopened = QSharedPointer<Database>::create();
    QVERIFY2(reopened->open(m_dbFile.fileName(), newKey, &error), qPrintable(error));
    QVERIFY(reopened->rootGroup()->entriesRecursive().size() > 0);

    auto oldPassword = QSharedPointer<CompositeKey>::create();
    oldPassword->addKey(QSharedPointer<PasswordKey>::create(QStringLiteral("a")));
    QVERIFY(!QSharedPointer<Database>::create()->open(m_dbFile.fileName(), oldPassword, &error));
}

void TestGuiModernUI::testDatabaseCredentialsWarnings()
{
    auto db = m_dbWidget->database();
    const auto oldKey = db->key();
    openSecuritySettings();

    // A weak password warns; Cancel keeps the key
    QMetaObject::invokeMethod(item("modernQuickSecurityChange_password"), "clicked");
    item("modernQuickSecurityPassword")->setProperty("text", QStringLiteral("abc"));
    item("modernQuickSecurityRepeat")->setProperty("text", QStringLiteral("abc"));
    MessageBox::setNextAnswer(MessageBox::Cancel);
    QVERIFY(!saveDatabaseSettings());
    QCOMPARE(db->key(), oldKey);

    // Below the minimum quality: refused
    config()->set(Config::Security_DatabasePasswordMinimumQuality, 3);
    MessageBox::setNextAnswer(MessageBox::Ok);
    QVERIFY(!saveDatabaseSettings());
    QCOMPARE(db->key(), oldKey);
    config()->set(Config::Security_DatabasePasswordMinimumQuality, 0);

    // Cancelling the editor clears both inputs and keeps the password
    QMetaObject::invokeMethod(item("modernQuickSecurityCancel_password"), "clicked");
    QTRY_VERIFY(item("modernQuickSecuritySet_password")->isVisible());
    QVERIFY(item("modernQuickSecurityPassword")->property("text").toString().isEmpty());
    QVERIFY(item("modernQuickSecurityRepeat")->property("text").toString().isEmpty());

    // Removing the only credential: "No password set" (Cancel keeps it) ...
    QMetaObject::invokeMethod(item("modernQuickSecurityRemove_password"), "clicked");
    auto answered = answerMessageBox(QMessageBox::RejectRole);
    QVERIFY(!saveDatabaseSettings());
    QVERIFY(answered->contains(QStringLiteral("You have not set a password")));
    QCOMPARE(db->key(), oldKey);

    // ... and continuing without a password ends at "No encryption key added"
    answered = answerMessageBox(QMessageBox::AcceptRole);
    MessageBox::setNextAnswer(MessageBox::Ok);
    QVERIFY(!saveDatabaseSettings());
    QVERIFY(answered->contains(QStringLiteral("You have not set a password")));
    QCOMPARE(db->key(), oldKey);

    // A missing key file is reported and nothing changes
    QMetaObject::invokeMethod(item("modernQuickSecurityAdd_password"), "clicked");
    item("modernQuickSecurityPassword")->setProperty("text", QStringLiteral("Synthetic-correct-horse-battery-staple"));
    item("modernQuickSecurityRepeat")->setProperty("text", QStringLiteral("Synthetic-correct-horse-battery-staple"));
    QMetaObject::invokeMethod(item("modernQuickSecurityAdditional"), "clicked");
    QMetaObject::invokeMethod(item("modernQuickSecurityAdd_keyFile"), "clicked");
    item("modernQuickDatabaseSecurity")->setProperty("keyFilePath", QStringLiteral("/nonexistent/synthetic.keyx"));
    MessageBox::setNextAnswer(MessageBox::Ok);
    QVERIFY(!saveDatabaseSettings());
    QCOMPARE(db->key(), oldKey);

    // Nothing touched in the Security tab: saving the general settings leaves the key and the KDF alone
    bridge()->closePage();
    const auto kdfSeed = db->kdf()->seed();
    openSecuritySettings();
    QVERIFY(saveDatabaseSettings());
    QCOMPARE(db->key(), oldKey);
    QCOMPARE(db->kdf()->seed(), kdfSeed);
}

void TestGuiModernUI::testDatabaseEncryption()
{
    auto db = m_dbWidget->database();
    openSecuritySettings();
    auto page = item("modernQuickDatabaseSecurity");
    auto security = bridge()->databaseSettings()->security();
    const auto initial = security->encryption();
    QCOMPARE(initial.value("kdf").toUuid(), db->kdf()->uuid());
    QCOMPARE(initial.value("cipher").toUuid(), db->cipher());

    // Advanced: ChaCha20 with a small Argon2id (fast for the test)
    page->setProperty("advanced", true);
    page->setProperty("cipher", KeePass2::CIPHER_CHACHA20.toString());
    QMetaObject::invokeMethod(page, "selectKdf", Q_ARG(QVariant, KeePass2::KDF_ARGON2ID.toString()));
    page->setProperty("rounds", 2);
    page->setProperty("memory", 8);
    page->setProperty("parallelism", 1);
    page->setProperty("dirty", true);
    QVERIFY(saveDatabaseSettings());
    QCOMPARE(db->cipher(), KeePass2::CIPHER_CHACHA20);
    QCOMPARE(db->kdf()->uuid(), KeePass2::KDF_ARGON2ID);
    QCOMPARE(db->kdf()->rounds(), 2);
    QCOMPARE(db->kdf().staticCast<Argon2Kdf>()->memory(), quint64(8 * 1024));
    QCOMPARE(db->kdf().staticCast<Argon2Kdf>()->parallelism(), quint32(1));
    QVERIFY(!db->metadata()->customData()->hasKey(QStringLiteral("KPXC_DECRYPTION_TIME_PREFERENCE")));

    // Round trip with the same password
    QString error;
    QVERIFY2(db->save(Database::Atomic, {}, &error), qPrintable(error));
    auto key = QSharedPointer<CompositeKey>::create();
    key->addKey(QSharedPointer<PasswordKey>::create(QStringLiteral("a")));
    auto reopened = QSharedPointer<Database>::create();
    QVERIFY2(reopened->open(m_dbFile.fileName(), key, &error), qPrintable(error));
    QCOMPARE(reopened->cipher(), KeePass2::CIPHER_CHACHA20);
    QCOMPARE(reopened->kdf()->uuid(), KeePass2::KDF_ARGON2ID);
    reopened.reset();

    // Too few AES-KDF rounds: the standard warning; Cancel changes nothing, keeping the number applies it
    openSecuritySettings();
    page = item("modernQuickDatabaseSecurity");
    page->setProperty("advanced", true);
    QMetaObject::invokeMethod(page, "selectKdf", Q_ARG(QVariant, KeePass2::KDF_AES_KDBX4.toString()));
    page->setProperty("rounds", 1000);
    page->setProperty("dirty", true);
    auto answered = answerMessageBox(QMessageBox::RejectRole);
    QVERIFY(!saveDatabaseSettings());
    QVERIFY(answered->contains(QStringLiteral("very low number of key transform rounds")));
    QCOMPARE(db->kdf()->uuid(), KeePass2::KDF_ARGON2ID);
    answered = answerMessageBox(QMessageBox::AcceptRole);
    QVERIFY(saveDatabaseSettings());
    QVERIFY(answered->contains(QStringLiteral("very low number of key transform rounds")));
    QCOMPARE(db->kdf()->uuid(), KeePass2::KDF_AES_KDBX4);
    QCOMPARE(db->kdf()->rounds(), 1000);

    // Basic: keeps the KDF, benchmarks the delay and remembers it
    openSecuritySettings();
    page = item("modernQuickDatabaseSecurity");
    page->setProperty("advanced", false);
    page->setProperty("decryptionTime", 100);
    QVERIFY(saveDatabaseSettings());
    QCOMPARE(db->kdf()->uuid(), KeePass2::KDF_AES_KDBX4);
    QCOMPARE(db->metadata()->customData()->value(QStringLiteral("KPXC_DECRYPTION_TIME_PREFERENCE")),
             QStringLiteral("100"));

    QVERIFY2(db->save(Database::Atomic, {}, &error), qPrintable(error));
    reopened = QSharedPointer<Database>::create();
    QVERIFY2(reopened->open(m_dbFile.fileName(), key, &error), qPrintable(error));
    QCOMPARE(reopened->kdf()->uuid(), KeePass2::KDF_AES_KDBX4);
}

void TestGuiModernUI::testApplicationSettings()
{
    bridge()->openSettings();
    QCOMPARE(bridge()->page(), QStringLiteral("settings"));
    QVERIFY(bridge()->settings());
    QTRY_VERIFY(item("modernQuickSettings"));

    // Values come from the same Config keys (inverted where the standard page inverts them)
    QCOMPARE(item("modernQuickSettings_confirmMoveToRecycleBin")->property("checked").toBool(),
             !config()->get(Config::Security_NoConfirmMoveEntryToRecycleBin).toBool());
    QMetaObject::invokeMethod(item("modernQuickSettingsPage_security"), "clicked");
    QTRY_VERIFY(item("modernQuickSettings_clearClipboard"));
    QCOMPARE(item("modernQuickSettings_clearClipboard")->property("checked").toBool(),
             config()->get(Config::Security_ClearClipboard).toBool());

    auto page = item("modernQuickSettings");
    auto set = [page](const QString& id, const QVariant& value) {
        QMetaObject::invokeMethod(page, "setValue", Q_ARG(QVariant, id), Q_ARG(QVariant, value));
    };
    set(QStringLiteral("clearClipboard"), true);
    set(QStringLiteral("clearClipboardTimeout"), 25);
    set(QStringLiteral("lockIdle"), true);
    set(QStringLiteral("lockIdleSeconds"), 5); // below the minimum of the standard page (10)
    set(QStringLiteral("confirmMoveToRecycleBin"), false);
    set(QStringLiteral("hideNotesPreview"), true);
    // Minimize after unlock turns lock on minimize off
    set(QStringLiteral("lockOnMinimize"), true);
    set(QStringLiteral("minimizeAfterUnlock"), true);
    // Not remembering databases removes the remembered list
    config()->set(Config::LastDatabases, QStringList{QStringLiteral("/tmp/synthetic.kdbx")});
    set(QStringLiteral("rememberLastDatabases"), false);
    QMetaObject::invokeMethod(item("modernQuickSettingsSave"), "clicked");
    QTRY_COMPARE(bridge()->page(), QString());

    QVERIFY(config()->get(Config::Security_ClearClipboard).toBool());
    QCOMPARE(config()->get(Config::Security_ClearClipboardTimeout).toInt(), 25);
    QVERIFY(config()->get(Config::Security_LockDatabaseIdle).toBool());
    QCOMPARE(config()->get(Config::Security_LockDatabaseIdleSeconds).toInt(), 10);
    QVERIFY(config()->get(Config::Security_NoConfirmMoveEntryToRecycleBin).toBool());
    QVERIFY(config()->get(Config::Security_HideNotes).toBool());
    // Stored as booleans, like the standard page
    QCOMPARE(config()->get(Config::Security_HideNotes).typeId(), QMetaType::Bool);
    QCOMPARE(config()->get(Config::Security_NoConfirmMoveEntryToRecycleBin).typeId(), QMetaType::Bool);
    QVERIFY(config()->get(Config::MinimizeAfterUnlock).toBool());
    QVERIFY(!config()->get(Config::Security_LockDatabaseMinimize).toBool());
    QVERIFY(config()->get(Config::LastDatabases).toStringList().isEmpty());

    // Ids that are not on the page are ignored
    QVERIFY(bridge()->settings() == nullptr);
    ModernUI::QuickSettings session;
    const auto before = config()->get(Config::GUI_Language);
    QVERIFY(session.save(
        {{QStringLiteral("GUI_Language"), QStringLiteral("xx")}, {QStringLiteral("clearClipboardTimeout"), 5000}}));
    QCOMPARE(config()->get(Config::GUI_Language), before);
    QCOMPARE(config()->get(Config::Security_ClearClipboardTimeout).toInt(), 999);

    // Cancel leaves everything as it was
    bridge()->openSettings();
    QTRY_VERIFY(item("modernQuickSettings"));
    QMetaObject::invokeMethod(
        item("modernQuickSettings"), "setValue", Q_ARG(QVariant, "hideNotesPreview"), Q_ARG(QVariant, false));
    QMetaObject::invokeMethod(item("modernQuickSettingsCancel"), "clicked");
    QTRY_COMPARE(bridge()->page(), QString());
    QVERIFY(config()->get(Config::Security_HideNotes).toBool());

    // Saving applied the settings (inactivity timer); turn it off again for the tests that follow
    QVERIFY(session.save({{QStringLiteral("lockIdle"), false}}));
    QApplication::processEvents();
}

void TestGuiModernUI::testApplicationSettingsPages()
{
    bridge()->openSettings();
    QTRY_VERIFY(item("modernQuickSettings"));
    auto page = item("modernQuickSettings");
    auto set = [page](const QString& id, const QVariant& value) {
        QMetaObject::invokeMethod(page, "setValue", Q_ARG(QVariant, id), Q_ARG(QVariant, value));
    };

    // Every page of the standard settings is here
    QStringList pages;
    for (const auto& value : bridge()->settings()->pages()) {
        pages << value.toMap().value("id").toString();
    }
    QCOMPARE(pages, QStringList({"general", "security", "browser", "ssh", "keeshare", "shortcuts"}));
    QMetaObject::invokeMethod(item("modernQuickSettingsPage_browser"), "clicked");
    QCOMPARE(page->property("currentPage").toString(), QStringLiteral("browser"));
    QTRY_VERIFY(item("modernQuickSettings_browserEnabled"));

    // Options that were only in the standard page
    set(QStringLiteral("fontSize"), 1);
    set(QStringLiteral("urlDoubleClickAction"), 2);
    set(QStringLiteral("hideWindowOnCopy"), true);
    set(QStringLiteral("hideWindowMode"), QStringLiteral("background"));
    set(QStringLiteral("backupFilePath"), QStringLiteral("/tmp/{DB_FILENAME}.bak"));
    set(QStringLiteral("useAlternativeSave"), true);
    set(QStringLiteral("alternativeSaveMethod"), 1);
    set(QStringLiteral("toolButtonStyle"), static_cast<int>(Qt::ToolButtonTextUnderIcon));
    set(QStringLiteral("autoTypeDelay"), 5000); // above the maximum of the standard page (1000)
    set(QStringLiteral("browserEnabled"), true);
    set(QStringLiteral("browserBestMatchOnly"), true);
    set(QStringLiteral("browserFirefox"), true);
    set(QStringLiteral("keeShareQuietSuccess"), true);
    set(QStringLiteral("keeShareImport"), true);
    // Dependent options follow, as in the standard page
    set(QStringLiteral("autoSaveAfterEveryChange"), true);
    QVERIFY(page->property("values").toMap().value("autoSaveOnExit").toBool());

    // KeeShare: a new own certificate; QML only sees the signer and the fingerprint
    const auto ownBefore = KeeShare::own();
    QMetaObject::invokeMethod(item("modernQuickSettingsGenerateCertificate"), "clicked");
    const auto fingerprint = page->property("fingerprint").toString();
    QVERIFY(!fingerprint.isEmpty());

    // Shortcuts: a free shortcut, then a conflicting one that is discarded
    const auto actions = ActionCollection::instance()->actions();
    QVERIFY(actions.size() > 2);
    const auto before0 = actions.at(0)->shortcut();
    const auto before1 = actions.at(1)->shortcut();
    QMetaObject::invokeMethod(page, "setShortcut", Q_ARG(QVariant, 0), Q_ARG(QVariant, "Ctrl+Shift+F9"));
    MessageBox::setNextAnswer(MessageBox::Discard);
    QMetaObject::invokeMethod(page, "setShortcut", Q_ARG(QVariant, 1), Q_ARG(QVariant, "Ctrl+Shift+F9"));
    QCOMPARE(page->property("shortcutChanges").toMap().size(), 1);
    // The capture accepts a key with a modifier only (ShortcutWidget)
    QVERIFY(bridge()->settings()->keySequence(Qt::Key_A, Qt::NoModifier).isEmpty());
    QVERIFY(bridge()->settings()->keySequence(Qt::Key_Shift, Qt::ShiftModifier).isEmpty());
    QCOMPARE(bridge()->settings()->keySequence(Qt::Key_A, Qt::ControlModifier).value("portable").toString(),
             QStringLiteral("Ctrl+A"));

    QMetaObject::invokeMethod(item("modernQuickSettingsSave"), "clicked");
    QTRY_COMPARE(bridge()->page(), QString());

    QCOMPARE(config()->get(Config::GUI_FontSizeOffset).toInt(), 1);
    QCOMPARE(config()->get(Config::URLDoubleClickAction).toInt(), 2);
    QVERIFY(config()->get(Config::DropToBackgroundOnCopy).toBool());
    QVERIFY(!config()->get(Config::MinimizeOnCopy).toBool());
    QCOMPARE(config()->get(Config::BackupFilePathPattern).toString(), QStringLiteral("/tmp/{DB_FILENAME}.bak"));
    QVERIFY(!config()->get(Config::UseAtomicSaves).toBool());
    QVERIFY(config()->get(Config::UseDirectWriteSaves).toBool());
    QCOMPARE(config()->get(Config::GUI_ToolButtonStyle).toInt(), static_cast<int>(Qt::ToolButtonTextUnderIcon));
    QCOMPARE(config()->get(Config::AutoTypeDelay).toInt(), 1000);
    QVERIFY(config()->get(Config::AutoSaveOnExit).toBool());
    QVERIFY(browserSettings()->isEnabled());
    QVERIFY(browserSettings()->bestMatchOnly());
    QVERIFY(browserSettings()->browserSupport(BrowserShared::FIREFOX));
    QVERIFY(config()->get(Config::KeeShare_QuietSuccess).toBool());
    QVERIFY(KeeShare::active().in);
    QCOMPARE(KeeShare::own().certificate.fingerprint(), fingerprint);
    QCOMPARE(actions.at(0)->shortcut(), QKeySequence(QStringLiteral("Ctrl+Shift+F9")));
    QCOMPARE(actions.at(1)->shortcut(), before1);

    // Leave things as they were for the tests that follow
    actions.at(0)->setShortcut(before0);
    ActionCollection::instance()->saveShortcuts();
    KeeShare::setOwn(ownBefore);
    browserSettings()->setEnabled(false);
    browserService()->setEnabled(false);
}

void TestGuiModernUI::testContextMenus()
{
    // Finds an item by text, depth first; returns its map or an empty one
    std::function<QVariantMap(const QVariantList&, const QString&)> find = [&find](const QVariantList& items,
                                                                                   const QString& text) {
        for (const auto& value : items) {
            const auto item = value.toMap();
            if (item.value("text").toString() == text) {
                return item;
            }
            const auto found = find(item.value("items").toList(), text);
            if (!found.isEmpty()) {
                return found;
            }
        }
        return QVariantMap();
    };
    auto plain = [](QAction* action) { return action->text().remove(QLatin1Char('&')); };

    selectEntry(QStringLiteral("Git Hosting"));
    const int row = rowOf(QStringLiteral("Demo Bank"));
    QSignalSpy menuSpy(bridge(), &QuickBridge::contextMenuRequested);
    QSignalSpy widgetSpy(m_dbWidget, &DatabaseWidget::entryContextMenuRequested);
    // Right-click selects the row and opens the Qt Quick mirror of MainWindow's entry menu (no QMenu)
    bridge()->showEntryContextMenu(row);
    QCOMPARE(m_dbWidget->currentSelectedEntry()->title(), QStringLiteral("Demo Bank"));
    QCOMPARE(menuSpy.count(), 1);
    QCOMPARE(widgetSpy.count(), 0);
    QVERIFY(!QApplication::activePopupWidget());
    auto menu = quickView()->findChild<QObject*>(QStringLiteral("modernQuickContextMenu"));
    QVERIFY(menu);
    QTRY_VERIFY(menu->property("opened").toBool());

    const auto items = menuSpy.first().first().toList();
    auto copyUsername = m_mainWindow->findChild<QAction*>(QStringLiteral("actionEntryCopyUsername"));
    auto editEntry = m_mainWindow->findChild<QAction*>(QStringLiteral("actionEntryEdit"));
    const auto copyItem = find(items, plain(copyUsername));
    QVERIFY(!copyItem.isEmpty());
    QCOMPARE(copyItem.value("shortcut").toString(), copyUsername->shortcut().toString(QKeySequence::NativeText));
    QVERIFY(!find(items, plain(editEntry)).isEmpty());
    // Dynamic submenus are filled by MainWindow (tags of the database, checked for the entry's tags)
    auto tagsMenu = m_mainWindow->findChild<QMenu*>(QStringLiteral("menuTags"));
    const auto tags = find(items, plain(tagsMenu->menuAction()));
    QVERIFY(!tags.value("items").toList().isEmpty());
    // No separator at either end or twice in a row
    QVERIFY(!items.first().toMap().value("separator").toBool());
    QVERIFY(!items.last().toMap().value("separator").toBool());
    for (int i = 1; i < items.size(); ++i) {
        QVERIFY(
            !(items.at(i).toMap().value("separator").toBool() && items.at(i - 1).toMap().value("separator").toBool()));
    }

    // Picking an item triggers the same QAction after the menu closes
    QSignalSpy triggered(copyUsername, &QAction::triggered);
    QMetaObject::invokeMethod(menu, "close");
    bridge()->triggerMenuItem(copyItem.value("id").toInt());
    QTRY_COMPARE(triggered.count(), 1);
    QTRY_VERIFY(!menu->property("opened").toBool());

    // Group menu: MainWindow's Groups menu
    auto model = qobject_cast<GroupModel*>(bridge()->groupModel());
    auto group = m_dbWidget->database()->rootGroup()->children().first();
    QSignalSpy groupSpy(m_dbWidget, &DatabaseWidget::groupContextMenuRequested);
    // Opens where the click was (scene coordinates), not at the cursor
    bridge()->showGroupContextMenu(model->index(group), QPointF(120, 140));
    QTRY_COMPARE(m_dbWidget->currentGroup(), group);
    QCOMPARE(groupSpy.count(), 0);
    QCOMPARE(menuSpy.count(), 2);
    auto newGroup = m_mainWindow->findChild<QAction*>(QStringLiteral("actionGroupNew"));
    QVERIFY(!find(menuSpy.last().first().toList(), plain(newGroup)).isEmpty());
    QTRY_VERIFY(menu->property("opened").toBool());
    QCOMPARE(menuSpy.last().at(1).toPointF(), QPointF(120, 140));
    auto menuItem = qobject_cast<QQuickItem*>(menu->property("contentItem").value<QObject*>());
    QVERIFY(menuItem);
    QTRY_COMPARE(menuItem->parentItem()->mapToScene(QPointF(0, 0)).toPoint(), QPoint(120, 140));
    // Locking closes an open menu
    m_dbWidget->database()->markAsClean();
    m_dbWidget->lock();
    QTRY_VERIFY(!menu->property("opened").toBool());
    QVERIFY(!QApplication::activePopupWidget());
}

void TestGuiModernUI::testDeleteToRecycleBin()
{
    // As upstream: deleting moves the entry to the Recycle Bin (without asking by default,
    // Security_NoConfirmMoveEntryToRecycleBin); deleting it there asks before removing it for good
    auto meta = m_dbWidget->database()->metadata();
    QVERIFY(meta->recycleBinEnabled());
    selectEntry(QStringLiteral("Demo Bank"));
    QPointer<Entry> entry = m_dbWidget->currentSelectedEntry();
    QVERIFY(entry);
    m_mainWindow->findChild<QAction*>(QStringLiteral("actionEntryDelete"))->trigger();
    QTRY_VERIFY(entry && meta->recycleBin() && entry->group() == meta->recycleBin());

    m_dbWidget->groupView()->setCurrentGroup(meta->recycleBin());
    QTRY_VERIFY(rowOf(QStringLiteral("Demo Bank")) >= 0);
    bridge()->selectEntry(rowOf(QStringLiteral("Demo Bank")));
    MessageBox::setNextAnswer(MessageBox::Cancel);
    m_mainWindow->findChild<QAction*>(QStringLiteral("actionEntryDelete"))->trigger();
    QApplication::processEvents();
    QVERIFY(entry);
    QCOMPARE(entry->group(), meta->recycleBin());
}

void TestGuiModernUI::testEntryColorsInList()
{
    // The entry's text and background colors (Properties) reach the list, as in the Classic entry table
    selectEntry(QStringLiteral("Demo Bank"));
    auto entry = m_dbWidget->currentSelectedEntry();
    QVERIFY(entry);
    auto model = bridge()->entryModel();
    const int textRole = model->roleNames().key("textColor");
    const int backgroundRole = model->roleNames().key("backgroundColor");
    const int row = rowOf(QStringLiteral("Demo Bank"));
    QCOMPARE(model->index(row, 0).data(textRole).toString(), QString());
    entry->setForegroundColor(QStringLiteral("#AA0000"));
    entry->setBackgroundColor(QStringLiteral("#ffee00"));
    QTRY_COMPARE(model->index(rowOf(QStringLiteral("Demo Bank")), 0).data(textRole).toString(),
                 QStringLiteral("#aa0000"));
    QCOMPARE(model->index(rowOf(QStringLiteral("Demo Bank")), 0).data(backgroundRole).toString(),
             QStringLiteral("#ffee00"));
    entry->setBackgroundColor(QString());
    QTRY_COMPARE(model->index(rowOf(QStringLiteral("Demo Bank")), 0).data(backgroundRole).toString(), QString());

    // Through the editor, as a user does
    openEditor(QStringLiteral("Mastodon"));
    auto mastodon = m_dbWidget->currentSelectedEntry();
    item("modernQuickEditor")->setProperty("fgColor", QStringLiteral("#8b4513"));
    item("modernQuickEditor")->setProperty("bgColor", QStringLiteral("#44ee44"));
    QVERIFY(saveEditor());
    QCOMPARE(mastodon->foregroundColor(), QStringLiteral("#8b4513"));
    QCOMPARE(mastodon->backgroundColor(), QStringLiteral("#44ee44"));
    QTRY_COMPARE(model->index(rowOf(QStringLiteral("Mastodon")), 0).data(textRole).toString(),
                 QStringLiteral("#8b4513"));

    // The row itself, at once: Entry does not announce a change of colors, the bridge does after a save
    QString shown;
    std::function<void(QQuickItem*)> walk = [&](QQuickItem* from) {
        if (from->property("backgroundColor").isValid()
            && from->property("title").toString() == QLatin1String("Mastodon")) {
            shown = from->property("backgroundColor").toString() + QLatin1Char('/')
                    + from->property("textColor").toString();
        }
        for (auto child : from->childItems()) {
            walk(child);
        }
    };
    walk(item("modernQuickEntries"));
    QCOMPARE(shown, QStringLiteral("#44ee44/#8b4513"));
}

void TestGuiModernUI::testGroupExpansionPersisted()
{
    auto model = qobject_cast<GroupModel*>(bridge()->groupModel());
    auto group = m_dbWidget->database()->rootGroup()->children().first();
    const auto index = model->index(group);
    // Stored in the database (Group::isExpanded), as the Classic group tree does
    bridge()->setGroupExpanded(index, false);
    QVERIFY(!group->isExpanded());
    QVERIFY(!bridge()->isGroupExpanded(index));
    bridge()->setGroupExpanded(index, true);
    QVERIFY(group->isExpanded());
    QVERIFY(bridge()->isGroupExpanded(index));
}

void TestGuiModernUI::testMoveEntryToGroup()
{
    selectEntry(QStringLiteral("Demo Bank"));
    auto entry = m_dbWidget->currentSelectedEntry();
    Group* target = nullptr;
    for (auto group : m_dbWidget->database()->rootGroup()->children()) {
        if (group != entry->group() && group != m_dbWidget->database()->metadata()->recycleBin()) {
            target = group;
            break;
        }
    }
    QVERIFY(target);
    auto model = qobject_cast<GroupModel*>(bridge()->groupModel());

    // Copy (Alt held while dropping): a new entry in the target group, the original stays
    const int before = target->entries().size();
    auto source = entry->group();
    QVERIFY(bridge()->moveEntryToGroup(rowOf(QStringLiteral("Demo Bank")), model->index(target), true));
    QCOMPARE(target->entries().size(), before + 1);
    QCOMPARE(entry->group(), source);

    // Move: same code path as dropping on the Classic group tree
    m_dbWidget->search(QStringLiteral("*"));
    QApplication::processEvents();
    int row = -1;
    for (int i = 0; i < m_dbWidget->entryView()->model()->rowCount(); ++i) {
        if (m_dbWidget->entryView()->entryFromIndex(m_dbWidget->entryView()->model()->index(i, 0)) == entry) {
            row = i;
        }
    }
    QVERIFY(row >= 0);
    // A move is asked first; without a yes the entry stays
    MessageBox::setNextAnswer(MessageBox::Cancel);
    QVERIFY(!bridge()->moveEntryToGroup(row, model->index(target)));
    QVERIFY(entry->group() != target);
    MessageBox::setNextAnswer(MessageBox::Move);
    QVERIFY(bridge()->moveEntryToGroup(row, model->index(target)));
    QTRY_COMPARE(entry->group(), target);
    QVERIFY(!bridge()->moveEntryToGroup(-1, model->index(target)));
    QVERIFY(!bridge()->moveEntryToGroup(row, QModelIndex()));
}

void TestGuiModernUI::testTypeAheadAndKeyboard()
{
    m_dbWidget->search(QStringLiteral("*"));
    QApplication::processEvents();
    const int git = rowOf(QStringLiteral("Git Hosting"));
    QCOMPARE(bridge()->findRow(QStringLiteral("git"), 0), git);
    QCOMPARE(bridge()->findRow(QStringLiteral("GIT H"), git), git);
    QCOMPARE(bridge()->findRow(QStringLiteral("zzz-no-match"), 0), -1);
    QCOMPARE(bridge()->findRow(QString(), 0), -1);

    // Keyboard navigation needs the window to have focus; skip that part on a busy desktop
    auto list = item("modernQuickEntries");
    QVERIFY(list);
    m_mainWindow->activateWindow();
    quickView()->quickWidget()->setFocus();
    list->forceActiveFocus();
    QTest::qWait(100);
    if (!list->hasActiveFocus()) {
        QSKIP("The test window could not get keyboard focus");
    }
    const int count = bridge()->entryModel()->rowCount();
    QTest::keyClick(quickView()->quickWidget(), Qt::Key_End);
    QTRY_COMPARE(bridge()->currentRow(), count - 1);
    QTest::keyClick(quickView()->quickWidget(), Qt::Key_Home);
    QTRY_COMPARE(bridge()->currentRow(), 0);
    QTest::keyClick(quickView()->quickWidget(), Qt::Key_Down);
    QTRY_COMPARE(bridge()->currentRow(), 1);
    QTest::keyClicks(quickView()->quickWidget(), QStringLiteral("git"));
    QTRY_COMPARE(bridge()->currentRow(), git);
}

void TestGuiModernUI::testSharedEngineAcrossTabs()
{
    TemporaryFile second;
    QVERIFY(second.copyFromFile(QDir(KEEPASSX_TEST_DATA_DIR).absoluteFilePath("ModernUIDemo.kdbx")));
    m_mainWindow->openDatabase(second.fileName(), QStringLiteral("a"));
    QTRY_COMPARE(m_tabWidget->count(), 2);
    auto other = m_tabWidget->currentDatabaseWidget();
    QVERIFY(other != m_dbWidget);
    QTRY_VERIFY_WITH_TIMEOUT(!other->isLocked(), 15000);
    QApplication::processEvents();

    auto otherView = other->findChild<ModernUI::QuickDatabaseView*>("modernQuickView");
    QVERIFY(otherView);
    QVERIFY(otherView->isReady());
    // One engine for all tabs; each tab has its own bridge and image namespace
    QCOMPARE(quickView()->quickWidget()->engine(), ModernUI::QuickDatabaseView::sharedEngine());
    QCOMPARE(otherView->quickWidget()->engine(), ModernUI::QuickDatabaseView::sharedEngine());
    QVERIFY(otherView->bridge() != bridge());
    auto group = m_dbWidget->database()->rootGroup();
    const auto iconA = bridge()->groupIcon(qobject_cast<GroupModel*>(bridge()->groupModel())->index(group));
    const auto iconB = otherView->bridge()->groupIcon(
        qobject_cast<GroupModel*>(otherView->bridge()->groupModel())->index(other->database()->rootGroup()));
    QVERIFY2(iconA != iconB, qPrintable(iconA));

    // Closing one tab leaves the other working
    QVERIFY(m_tabWidget->closeDatabaseTab(other));
    QTRY_COMPARE(m_tabWidget->count(), 1);
    QVERIFY(quickView()->isReady());
    selectEntry(QStringLiteral("Demo Bank"));
    QCOMPARE(bridge()->entryTitle(), QStringLiteral("Demo Bank"));
    second.remove();
}

void TestGuiModernUI::testThemeFileRoundTrip()
{
    auto appearance = Appearance::defaults();
    appearance.accent = QStringLiteral("#336699");
    appearance.density = ModernUI::Density::Compact;
    appearance.corners = ModernUI::Corners::Round;
    appearance.avatarStyle = ModernUI::AvatarStyle::Icons;
    appearance.showSecondaryLine = false;
    appearance.setPanelColor(ColorRole::Sidebar, false, QColor("#eef2f8"));
    appearance.setPanelColor(ColorRole::Details, true, QColor("#101820"));

    const auto data = appearance.toThemeFile(QStringLiteral("  Ocean\nBlue  "));
    QVERIFY(data.size() < Appearance::MaxThemeFileSize);

    QString name;
    QString error;
    const auto loaded = Appearance::fromThemeFile(data, &name, &error);
    QVERIFY2(loaded, qPrintable(error));
    QCOMPARE(name, QStringLiteral("Ocean Blue"));
    QCOMPARE(loaded->accent, QStringLiteral("#336699"));
    QCOMPARE(loaded->density, ModernUI::Density::Compact);
    QCOMPARE(loaded->corners, ModernUI::Corners::Round);
    QCOMPARE(loaded->avatarStyle, ModernUI::AvatarStyle::Icons);
    QCOMPARE(loaded->showSecondaryLine, false);
    QCOMPARE(loaded->panelColor(ColorRole::Sidebar, false), QColor("#eef2f8"));
    QCOMPARE(loaded->panelColor(ColorRole::Details, true), QColor("#101820"));
    QVERIFY(!loaded->panelColor(ColorRole::Sidebar, true).isValid());
}

void TestGuiModernUI::testThemeFileRejectsInvalidData()
{
    QString error;
    QVERIFY(!Appearance::fromThemeFile("not json", nullptr, &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(!Appearance::fromThemeFile(R"({"format":"something-else","version":1})"));
    QVERIFY(!Appearance::fromThemeFile(R"({"format":"keepassxc-modern-theme","version":99})"));
    QVERIFY(!Appearance::fromThemeFile(R"(["keepassxc-modern-theme"])"));
    QByteArray huge(Appearance::MaxThemeFileSize + 1, ' ');
    QVERIFY(!Appearance::fromThemeFile(huge, nullptr, &error));

    // Values outside the allowed forms and unknown keys (style sheets of earlier versions) are ignored
    QJsonObject light{{"sidebar", "red"}, {"list", "#12345"}, {"details", "#fafafa"}, {"cards", "url(x)"}};
    QJsonObject object{{"format", "keepassxc-modern-theme"},
                       {"version", 1},
                       {"name", QString(200, QChar('x'))},
                       {"accent", "javascript:alert(1)"},
                       {"density", "huge"},
                       {"customStyleSheet", "QLineEdit { lineedit-password-mask-delay: 100000; }"},
                       {"styleSheet", "QWidget {}"},
                       {"light", light}};
    QString name;
    const auto loaded = Appearance::fromThemeFile(QJsonDocument(object).toJson(), &name, &error);
    QVERIFY2(loaded, qPrintable(error));
    QCOMPARE(name.size(), Appearance::MaxThemeNameLength);
    QCOMPARE(loaded->accent, Appearance::defaults().accent);
    QCOMPARE(loaded->density, ModernUI::Density::Comfortable);
    QCOMPARE(loaded->colorsLight.size(), 1);
    QCOMPARE(loaded->panelColor(ColorRole::Details, false), QColor("#fafafa"));
}

void TestGuiModernUI::testGeneratedPalettesAreReadable()
{
    bridge()->openAppearance();
    QPointer<ModernUI::QuickThemeEditor> editor = bridge()->appearance();
    QVERIFY(editor);
    for (const auto& theme : {QStringLiteral("light"), QStringLiteral("dark")}) {
        config()->set(Config::GUI_ApplicationTheme, theme);
        kpxcApp->applyTheme();
        for (const auto& tint : {"#7a7a80", "#3d7bd9", "#0e9f6e", "#d9467a", "#d97a2b", "#ffff00"}) {
            for (qreal intensity : {0.0, 0.5, 1.0}) {
                editor->generate(QColor(tint), intensity);
                for (const auto& check : editor->contrast()) {
                    const auto map = check.toMap();
                    QVERIFY2(map.value("pass").toBool(),
                             qPrintable(QStringLiteral("%1 %2 %3 %4: %5")
                                            .arg(theme, tint)
                                            .arg(intensity)
                                            .arg(map.value("label").toString())
                                            .arg(map.value("ratio").toDouble())));
                }
            }
        }
    }
    QVERIFY(Appearance::current().hasPanelColors(false));
    QVERIFY(Appearance::current().hasPanelColors(true));
    editor->resetToDefaults();
    bridge()->closePage();
    QTRY_VERIFY(!editor);
}

void TestGuiModernUI::testAppearancePage()
{
    // Opened from the sidebar as a page of the main window
    QMetaObject::invokeMethod(item("modernQuickSidebarAppearance"), "clicked");
    QCOMPARE(bridge()->page(), QStringLiteral("appearance"));
    QPointer<ModernUI::QuickThemeEditor> editor = bridge()->appearance();
    QVERIFY(editor);
    QTRY_VERIFY(item("modernQuickAppearance"));
    QVERIFY(item("modernQuickSidebarAppearance")->property("selected").toBool());
    QVERIFY(findItem(item("modernQuickAppearance"), "modernThemePreview"));

    // Accent
    const auto presets = editor->accentPresets();
    QVERIFY(presets.size() > 1);
    const auto accent = presets.last().toMap().value("id").toString();
    QMetaObject::invokeMethod(item(QStringLiteral("modernQuickAppearanceAccent_%1").arg(accent)), "clicked");
    QCOMPARE(Appearance::current().accent, accent);
    QCOMPARE(editor->accent(), accent);
    editor->setCustomAccent(QColor("#8844cc"));
    QVERIFY(Appearance::current().hasCustomAccent());
    QVERIFY(editor->customAccent());

    // Theme cards: picking one applies its palette; colors changed by hand show as "Custom"
    const auto palettes = editor->palettePresets();
    QVERIFY(palettes.size() > 1);
    for (const auto& preset : palettes) {
        QCOMPARE(preset.toMap().value("swatches").toList().size(), 4);
    }
    const auto paletteId = palettes.at(1).toMap().value("id").toString();
    QMetaObject::invokeMethod(item(QStringLiteral("modernQuickAppearanceTheme_%1").arg(paletteId)), "clicked");
    QCOMPARE(Appearance::current().matchingPalette(), paletteId);
    QTRY_VERIFY(!item("modernQuickAppearanceTheme_custom")->isVisible());
    QTRY_VERIFY(item(QStringLiteral("modernQuickAppearanceTheme_%1").arg(paletteId))->property("selected").toBool());

    editor->setAreaColor(QStringLiteral("sidebar"), QColor("#f3eee4"));
    const bool dark = editor->editingDark();
    QCOMPARE(Appearance::current().panelColor(ColorRole::Sidebar, dark), QColor("#f3eee4"));
    QTRY_VERIFY(item("modernQuickAppearanceTheme_custom")->isVisible());
    editor->resetArea(QStringLiteral("sidebar"));
    QVERIFY(Appearance::current().panelColor(ColorRole::Sidebar, dark) != QColor("#f3eee4"));

    // Layout
    QMetaObject::invokeMethod(item("modernQuickAppearanceDensity"), "activated", Q_ARG(QString, "compact"));
    QCOMPARE(Appearance::current().density, ModernUI::Density::Compact);
    QMetaObject::invokeMethod(item("modernQuickAppearanceCorners"), "activated", Q_ARG(QString, "square"));
    QCOMPARE(Appearance::current().corners, ModernUI::Corners::Square);
    editor->setSecondaryLine(false);
    QVERIFY(!Appearance::current().showSecondaryLine);
    // The Qt Quick views follow immediately
    QTRY_COMPARE(ModernUI::QuickDatabaseView::sharedTheme()->property("entryRowHeight").toInt(),
                 Appearance::current().entryRowHeight());
    QVERIFY(!ModernUI::QuickDatabaseView::sharedTheme()->property("showSecondaryLine").toBool());

    // Mode tiles set the application theme (View > Theme) and stay set
    const auto before = config()->get(Config::GUI_ApplicationTheme).toString();
    const auto other = kpxcApp->isDarkTheme() ? QStringLiteral("light") : QStringLiteral("dark");
    QMetaObject::invokeMethod(item(QStringLiteral("modernQuickAppearanceMode_%1").arg(other)), "clicked");
    // The page follows at once; the application is restyled a moment later (testThemeSwitchShowsSceneFirst)
    QCOMPARE(editor->mode(), other);
    QCOMPARE(editor->editingDark(), other == QLatin1String("dark"));
    QTRY_COMPARE(config()->get(Config::GUI_ApplicationTheme).toString(), other);
    QTRY_COMPARE(kpxcApp->isDarkTheme(), other == QLatin1String("dark"));
    QCOMPARE(editor->mode(), other);
    QTRY_VERIFY(item(QStringLiteral("modernQuickAppearanceMode_%1").arg(other))->property("selected").toBool());

    // Reset
    QMetaObject::invokeMethod(item("modernQuickAppearanceReset"), "clicked");
    QCOMPARE(Appearance::current().density, Appearance::defaults().density);

    // Done closes the page; the mode chosen stays
    QMetaObject::invokeMethod(item("modernQuickAppearanceDone"), "clicked");
    QTRY_VERIFY(!editor);
    QCOMPARE(bridge()->page(), QString());
    QCOMPARE(config()->get(Config::GUI_ApplicationTheme).toString(), other);
    editor.clear();
    config()->set(Config::GUI_ApplicationTheme, before);
    kpxcApp->applyTheme();

    // Locking closes the page
    bridge()->openAppearance();
    QVERIFY(bridge()->appearance());
    m_dbWidget->database()->markAsClean();
    m_dbWidget->lock();
    QTRY_VERIFY(m_dbWidget->isLocked());
    QCOMPARE(bridge()->page(), QString());
}

void TestGuiModernUI::testTagColorsAndStyle()
{
    auto db = m_dbWidget->database();
    const auto tags = db->tagList();
    QVERIFY(!tags.isEmpty());
    const auto tag = tags.first();
    db->markAsClean();

    // A color for a tag is kept in the database's custom data and marks it modified
    bridge()->setTagColor(tag, QStringLiteral("#0090FF"));
    QCOMPARE(bridge()->tagColors().value(tag).toString(), QStringLiteral("#0090ff"));
    QVERIFY(db->metadata()->customData()->contains(QStringLiteral("KPXC_MODERNUI_TAG_COLORS")));
    QVERIFY(db->isModified());
    // Unknown tags and invalid colors are not stored; invalid stored data is ignored
    bridge()->setTagColor(QStringLiteral("no such tag"), QStringLiteral("#ff0000"));
    QVERIFY(!bridge()->tagColors().contains(QStringLiteral("no such tag")));
    bridge()->setTagColor(tag, QStringLiteral("not a color"));
    QVERIFY(!bridge()->tagColors().contains(tag));
    db->metadata()->customData()->set(QStringLiteral("KPXC_MODERNUI_TAG_COLORS"),
                                      QStringLiteral("{\"%1\": \"red; drop\", \"x\": 3}").arg(tag));
    QVERIFY(bridge()->tagColors().isEmpty());
    bridge()->setTagColor(tag, QStringLiteral("#46a758"));

    // The sidebar row and the chips use it
    int row = -1;
    for (int i = 0; i < bridge()->tagModel()->rowCount(); ++i) {
        if (bridge()->tagKind(i) == QLatin1String("tag")
            && bridge()->tagModel()->index(i, 0).data().toString() == tag) {
            row = i;
        }
    }
    QVERIFY(row >= 0);
    const auto rowName = QStringLiteral("modernQuickTag_%1").arg(row);
    QTRY_VERIFY(item(rowName));
    QTRY_COMPARE(item(rowName)->property("iconColor").toString(), QStringLiteral("#46a758"));

    // The menu (a Popup, not an item): picking a swatch sets the color
    auto menu = quickView()->rootItem()->findChild<QObject*>("modernQuickTagMenu");
    QVERIFY(menu);
    QMetaObject::invokeMethod(menu,
                              "openFor",
                              Q_ARG(QVariant, row),
                              Q_ARG(QVariant, tag),
                              Q_ARG(QVariant, QVariant::fromValue<QObject*>(item(rowName))),
                              Q_ARG(QVariant, QPointF(10, 10)));
    QTRY_VERIFY(menu->property("opened").toBool());
    QMetaObject::invokeMethod(menu, "pick", Q_ARG(QVariant, QStringLiteral("#e5484d")));
    QTRY_VERIFY(!menu->property("opened").toBool());
    QCOMPARE(bridge()->tagColors().value(tag).toString(), QStringLiteral("#e5484d"));

    // Removing the tag asks as the standard sidebar does; Cancel keeps it, Remove drops it and its color
    MessageBox::setNextAnswer(MessageBox::Cancel);
    bridge()->removeTagRow(row);
    QVERIFY(db->tagList().contains(tag));
    MessageBox::setNextAnswer(MessageBox::Remove);
    bridge()->removeTagRow(row);
    // The tag list is refreshed asynchronously by Database
    QTRY_VERIFY(!db->tagList().contains(tag));
    QVERIFY(!bridge()->tagColors().contains(tag));

    // Chip style lives in Appearance, is saved and goes into theme files
    bridge()->openAppearance();
    auto editor = bridge()->appearance();
    QTRY_VERIFY(item("modernQuickAppearanceTags"));
    QMetaObject::invokeMethod(item("modernQuickAppearanceTagStyle"), "activated", Q_ARG(QString, "outline"));
    QMetaObject::invokeMethod(item("modernQuickAppearanceTagTint"), "activated", Q_ARG(QString, "accent"));
    QCOMPARE(Appearance::current().tagStyle, ModernUI::TagStyle::Outline);
    QCOMPARE(Appearance::current().tagTint, ModernUI::TagTint::Accent);
    QCOMPARE(config()->get(Config::GUI_ModernTagStyle).toString(), QStringLiteral("outline"));
    QTRY_COMPARE(ModernUI::QuickDatabaseView::sharedTheme()->property("tagStyle").toString(),
                 QStringLiteral("outline"));
    const auto file = Appearance::current().toThemeFile(QStringLiteral("Tags"));
    auto loaded = Appearance::fromThemeFile(file);
    QVERIFY(loaded);
    QCOMPARE(loaded->tagStyle, ModernUI::TagStyle::Outline);
    QCOMPARE(loaded->tagTint, ModernUI::TagTint::Accent);
    editor->resetToDefaults();
    QCOMPARE(Appearance::current().tagStyle, ModernUI::TagStyle::Subtle);
    bridge()->closePage();
}

// Switching light/dark restyles every widget of the application, which blocks for a moment. The scene shows
// the new theme at once and the application follows.
void TestGuiModernUI::testThemeSwitchShowsSceneFirst()
{
    bridge()->openAppearance();
    QTRY_VERIFY(bridge()->appearance());
    auto appearance = bridge()->appearance();
    const auto original = config()->get(Config::GUI_ApplicationTheme).toString();
    const bool wasDark = kpxcApp->isDarkTheme();
    const QString target = wasDark ? QStringLiteral("light") : QStringLiteral("dark");

    appearance->setMode(target);
    // At once: the scene and the selected option; the application has not been restyled yet
    QCOMPARE(ModernUI::Theme::current().isDark(), !wasDark);
    QCOMPARE(appearance->mode(), target);
    QCOMPARE(kpxcApp->isDarkTheme(), wasDark);
    // Then the application catches up and the setting is stored
    QTRY_COMPARE(kpxcApp->isDarkTheme(), !wasDark);
    QTRY_COMPARE(config()->get(Config::GUI_ApplicationTheme).toString(), target);
    QCOMPARE(ModernUI::Theme::current().isDark(), !wasDark);
    QCOMPARE(appearance->mode(), target);

    // Two quick choices: only the last one is applied
    appearance->setMode(wasDark ? QStringLiteral("dark") : QStringLiteral("light"));
    appearance->setMode(target);
    QTest::qWait(1500);
    QCOMPARE(kpxcApp->isDarkTheme(), !wasDark);
    QCOMPARE(config()->get(Config::GUI_ApplicationTheme).toString(), target);

    appearance->setMode(wasDark ? QStringLiteral("dark") : QStringLiteral("light"));
    QTRY_COMPARE(kpxcApp->isDarkTheme(), wasDark);
    config()->set(Config::GUI_ApplicationTheme, original);
}

// The Classic search runs twice for a tag (at once and again from the search field's typing timer). The
// second, identical result must not rebuild the list: it shows as a flicker.
void TestGuiModernUI::testTagSearchBuildsListOnce()
{
    auto model = bridge()->entryModel();
    auto tags = bridge()->tagModel();
    int tagRow = -1;
    for (int row = 0; row < tags->rowCount(); ++row) {
        if (tags->index(row, 0).data(Qt::UserRole).toString() == QLatin1String("has:totp")) {
            tagRow = row;
        }
    }
    QVERIFY(tagRow >= 0);

    QSignalSpy resets(model, &QAbstractItemModel::modelReset);
    QSignalSpy sourceResets(m_dbWidget->entryView()->model(), &QAbstractItemModel::modelReset);
    bridge()->activateTag(tagRow);
    QApplication::processEvents();
    const int rows = model->rowCount();
    QVERIFY(rows > 0);
    const int title = model->roleNames().key("title");
    const auto first = model->index(0, 0).data(title).toString();
    const int resetsAtOnce = resets.count();
    QVERIFY(resetsAtOnce >= 1);
    // Past the typing timer of the search field (500 ms)
    QTest::qWait(900);
    QVERIFY2(sourceResets.count() > 1, "the Classic search no longer runs twice: this guard can go");
    QCOMPARE(resets.count(), resetsAtOnce);
    QCOMPARE(model->rowCount(), rows);
    QCOMPARE(model->index(0, 0).data(title).toString(), first);
    QCOMPARE(bridge()->currentRow(), 0);

    // A different result is still a new list
    bridge()->showAllEntries();
    QTRY_VERIFY(model->rowCount() > rows);
    QVERIFY(resets.count() > resetsAtOnce);
}

// {PASSWORD} in the URL (https://user:{PASSWORD}@host) or in another field is an ordinary pattern. The details
// pane shows those fields as plain strings, so the password must not come out through them.
void TestGuiModernUI::testDetailsNeverShowPasswordPlaceholder()
{
    selectEntry(QStringLiteral("Demo Bank"));
    auto entry = m_dbWidget->currentSelectedEntry();
    QVERIFY(entry);
    const auto password = QStringLiteral("S3cret-placeholder-probe");
    entry->setPassword(password);
    entry->setUrl(QStringLiteral("https://user:{PASSWORD}@bank.example.com"));
    entry->setNotes(QStringLiteral("pin {PASSWORD} end"));
    entry->setUsername(QStringLiteral("u-{PASSWORD}"));
    QApplication::processEvents();

    QVERIFY(!bridge()->entryUrl().contains(password));
    QVERIFY(bridge()->entryUrl().contains(QStringLiteral("bank.example.com")));
    QVERIFY(!bridge()->entryNotes().contains(password));
    QVERIFY(!bridge()->entryUsername().contains(password));
    QVERIFY(!bridge()->entryTitle().contains(password));
    // Nothing in the scene holds it either
    for (const auto& value : qmlStringValues()) {
        QVERIFY2(!value.contains(password), qPrintable(value.left(60)));
    }
}

void TestGuiModernUI::testDetailsHonorHideUsernames()
{
    selectEntry(QStringLiteral("Demo Bank"));
    auto entry = m_dbWidget->currentSelectedEntry();
    QVERIFY(entry && !entry->username().isEmpty());
    QCOMPARE(bridge()->entryUsername(), entry->username());
    config()->set(Config::GUI_HideUsernames, true);
    QVERIFY(!bridge()->entryUsername().contains(entry->username()));
    QVERIFY(!bridge()->entryUsername().isEmpty());
    config()->set(Config::GUI_HideUsernames, false);
}

// A session can be closed from outside (lock, reload from disk) while one of its own confirmations is open.
// It must stay alive until that dialog returns, and must not act on the answer.
void TestGuiModernUI::testSessionOutlivesItsOwnDialog()
{
    openEditor(QStringLiteral("Demo Bank"));
    auto entry = m_dbWidget->currentSelectedEntry();
    entry->attachments()->set(QStringLiteral("keep.txt"), QByteArray("synthetic"));
    bridge()->editor()->cancel();
    QTRY_VERIFY(!bridge()->editor());
    openEditor(QStringLiteral("Demo Bank"));
    QPointer<ModernUI::QuickEntryEditor> editor = bridge()->editor();
    QVERIFY(editor);

    bool closedWhileOpen = false;
    bool aliveWhileOpen = false;
    bool answered = false;
    // 1. With the "Confirm remove" box open, the database is replaced: the bridge closes the editor
    QTimer::singleShot(150, this, [&] {
        if (!qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
            return;
        }
        emit m_dbWidget->databaseReplaced(m_dbWidget->database(), m_dbWidget->database());
        closedWhileOpen = !bridge()->editor();
    });
    // 2. Later, still inside the box: the session object must be there; then the user confirms
    QTimer::singleShot(600, this, [&] {
        aliveWhileOpen = !editor.isNull();
        if (auto box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
            for (auto button : box->buttons()) {
                if (box->buttonRole(button) == QMessageBox::DestructiveRole
                    || box->buttonRole(button) == QMessageBox::AcceptRole
                    || box->buttonRole(button) == QMessageBox::YesRole) {
                    answered = true;
                    button->click();
                    return;
                }
            }
            box->reject();
        }
    });
    editor->removeAttachment(QStringLiteral("keep.txt"));
    QVERIFY(closedWhileOpen);
    QVERIFY(aliveWhileOpen);
    QVERIFY(answered);
    // The answer came for a page that was closed: nothing was removed, and the session goes away now
    QTRY_VERIFY(editor.isNull());
    QVERIFY(entry->attachments()->hasKey(QStringLiteral("keep.txt")));
    QVERIFY(!bridge()->editor());
}

// The tooltip of the Basic style lays its text out as rich text when it looks like markup. Tooltips that
// can carry a name from the database go through PlainToolTip; the attached ToolTip is left to fixed texts.
void TestGuiModernUI::testTooltipsArePlainText()
{
    QDir sources(QStringLiteral(":/modernquick"));
    const auto files = sources.entryList({QStringLiteral("*.qml")});
    QVERIFY(files.size() > 20);
    QVERIFY(files.contains(QStringLiteral("PlainToolTip.qml")));
    for (const auto& name : files) {
        QFile file(sources.filePath(name));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto text = QString::fromUtf8(file.readAll());
        if (name == QLatin1String("PlainToolTip.qml")) {
            QVERIFY(text.contains(QStringLiteral("textFormat: Text.PlainText")));
            continue;
        }
        if (name == QLatin1String("DatabaseSecurity.qml")) {
            // One fixed, translated text
            QCOMPARE(text.count(QStringLiteral("ToolTip.text:")), 1);
            QVERIFY(text.contains(QStringLiteral("ToolTip.text: page.texts.formatTip")));
            continue;
        }
        QVERIFY2(!text.contains(QStringLiteral("ToolTip.text")), qPrintable(name));
    }

    // The component itself: markup stays text, and its image is never asked for
    const int blockedBefore = ModernUI::QuickDatabaseView::blockedRequests();
    QQmlComponent component(ModernUI::QuickDatabaseView::sharedEngine(),
                            QUrl(QStringLiteral("qrc:/modernquick/PlainToolTip.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    QScopedPointer<QObject> tip(component.create(quickView()->quickWidget()->rootContext()));
    QVERIFY(tip);
    const auto markup = QStringLiteral("<b>name</b><img src=\"https://tracker.example/x.png\">");
    tip->setProperty("text", markup);
    auto content = tip->property("contentItem").value<QQuickItem*>();
    QVERIFY(content);
    QCOMPARE(content->property("textFormat").toInt(), int(Qt::PlainText));
    QCOMPARE(content->property("text").toString(), markup);
    QApplication::processEvents();
    QCOMPARE(ModernUI::QuickDatabaseView::blockedRequests(), blockedBefore);
}

// A secret must not reach the details or the list through another field, a reference or a conversion
void TestGuiModernUI::testIndirectPlaceholdersStayMasked()
{
    selectEntry(QStringLiteral("Demo Bank"));
    auto entry = m_dbWidget->currentSelectedEntry();
    QVERIFY(entry);
    const auto title = entry->title();
    const auto password = QStringLiteral("Indirect-pw-probe");
    const auto attribute = QStringLiteral("Attr-secret-probe");
    entry->setPassword(password);
    entry->attributes()->set(QStringLiteral("Hidden"), attribute, true);
    entry->attributes()->set(QStringLiteral("Plain"), QStringLiteral("plain-value"), false);
    entry->setUsername(QStringLiteral("{PASSWORD}"));
    entry->setUrl(QStringLiteral("https://{USERNAME}@bank.example.com/{S:Hidden}"));
    entry->setNotes(QStringLiteral("a {USERNAME} b {S:Hidden} c {REF:P@I:{UUID}} d {T-CONV:/{PASSWORD}/upper/} "
                                   "e {T-CONV:/{USERNAME}/base64/} f {URL:USERINFO} g {S:Plain} h {REF:U@I:{UUID}}"));
    entry->setTitle(QStringLiteral("{USERNAME}"));
    QApplication::processEvents();

    QStringList shown{bridge()->entryTitle(), bridge()->entryUsername(), bridge()->entryUrl(), bridge()->entryNotes()};
    shown += qmlStringValues();
    const QStringList secrets{
        password, password.toUpper(), QString::fromLatin1(password.toUtf8().toBase64()), attribute};
    for (const auto& value : shown) {
        for (const auto& secret : secrets) {
            QVERIFY2(!value.contains(secret), qPrintable(value.left(80)));
        }
    }
    // What carries no secret is still resolved
    QVERIFY(bridge()->entryNotes().contains(QStringLiteral("g plain-value")));
    QVERIFY(bridge()->entryUrl().contains(QStringLiteral("bank.example.com")));
    QVERIFY(!bridge()->entryNotes().contains(QStringLiteral("{S:Hidden}")));

    entry->setTitle(title);
    entry->setUsername(QStringLiteral("user"));
    entry->setUrl(QString());
    entry->setNotes(QString());
    QApplication::processEvents();
}

// The Classic lock knows nothing of the Qt Quick editors: the bridge asks before the changes are lost
void TestGuiModernUI::testLockOffersToSaveEdits()
{
    openEditor(QStringLiteral("Demo Bank"));
    auto entry = m_dbWidget->currentSelectedEntry();
    QVERIFY(entry && bridge()->editor());
    const auto title = entry->title();

    // "Discard": nothing is saved, and the editor stays until the database really locks
    item("modernQuickEditorTitle")->setProperty("text", QStringLiteral("Dropped before lock"));
    bridge()->editor()->setModified(true);
    MessageBox::setNextAnswer(MessageBox::Discard);
    emit m_dbWidget->databaseLockRequested();
    QVERIFY(bridge()->editor());
    QCOMPARE(entry->title(), title);

    // "Save": the form is saved as its own Save button would
    item("modernQuickEditorTitle")->setProperty("text", QStringLiteral("Kept before lock"));
    MessageBox::setNextAnswer(MessageBox::Save);
    emit m_dbWidget->databaseLockRequested();
    QTRY_VERIFY(!bridge()->editor());
    QCOMPARE(entry->title(), QStringLiteral("Kept before lock"));

    // Same question before a reload from disk
    openEditor(QStringLiteral("Kept before lock"));
    item("modernQuickEditorTitle")->setProperty("text", title);
    bridge()->editor()->setModified(true);
    MessageBox::setNextAnswer(MessageBox::Save);
    emit m_dbWidget->reloadBegin();
    QTRY_VERIFY(!bridge()->editor());
    QCOMPARE(entry->title(), title);

    // An unmodified editor asks nothing
    openEditor(title);
    emit m_dbWidget->databaseLockRequested();
    QVERIFY(bridge()->editor());
    bridge()->editor()->cancel();
    QTRY_VERIFY(!bridge()->editor());
}

// Hiding a protected value takes it out of its input (QuickEntryEditor::concealField()). Undo must not
// bring it back into the hidden input.
void TestGuiModernUI::testConcealedInputsKeepNoUndoHistory()
{
    auto context = quickView()->quickWidget()->rootContext();
    const QList<QByteArray> sources{
        "import QtQuick\nimport QtQuick.Controls.Basic\nTextArea {}",
        "import QtQuick\nimport QtQuick.Controls.Basic\nTextField { echoMode: TextInput.Password }",
        "import QtQuick\nimport QtQuick.Controls.Basic\nTextField {}"};
    for (const auto& source : sources) {
        QQmlComponent component(ModernUI::QuickDatabaseView::sharedEngine());
        component.setData(source, QUrl(QStringLiteral("qrc:/modernquick/probe.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        QScopedPointer<QObject> input(component.create(context));
        QVERIFY(input);
        QVERIFY(QMetaObject::invokeMethod(input.data(), "insert", Q_ARG(int, 0), Q_ARG(QString, "typed-secret")));
        QCOMPARE(input->property("text").toString(), QStringLiteral("typed-secret"));
        input->setProperty("text", QString());
        QVERIFY2(!input->property("canUndo").toBool(), source.constData());
        QMetaObject::invokeMethod(input.data(), "undo");
        QVERIFY2(input->property("text").toString().isEmpty(), source.constData());
    }
}

// "Add field" puts the caret in the new field's name, and it must be drawn there before anything is typed
void TestGuiModernUI::testNewFieldShowsCursor()
{
    openEditor(QStringLiteral("Demo Bank"));
    auto editorItem = item("modernQuickEditor");
    QVERIFY(editorItem);
    m_mainWindow->show();
    m_mainWindow->raise();
    m_mainWindow->activateWindow();
    if (!QTest::qWaitForWindowActive(m_mainWindow.data(), 2000)) {
        QSKIP("The window cannot be activated here: no caret is drawn at all");
    }
    quickView()->quickWidget()->setFocus();
    QApplication::processEvents();
    // A real click, as the user does: the button takes the focus on press
    auto button = item("modernQuickEditorAddField");
    QVERIFY(button);
    QTest::mouseClick(quickView()->quickWidget(),
                      Qt::LeftButton,
                      {},
                      button->mapToScene(QPointF(button->width() / 2, button->height() / 2)).toPoint());
    QTest::qWait(300);

    QList<QQuickItem*> names;
    std::function<void(QQuickItem*)> collect = [&](QQuickItem* from) {
        if (from->objectName() == QLatin1String("modernQuickFieldName")) {
            names << from;
        }
        for (auto child : from->childItems()) {
            collect(child);
        }
    };
    collect(editorItem);
    QVERIFY(!names.isEmpty());
    auto name = names.last();
    if (!name->property("activeFocus").toBool()) {
        QSKIP("The window lost the focus meanwhile");
    }
    // The caret blinks: look at the strip where it stands over more than one period. The field is empty,
    // so nothing else there has the input's own color.
    const auto wanted = name->property("color").value<QColor>();
    const auto strip = name->mapRectToScene(QRectF(-1, 0, 4, name->height())).toAlignedRect();
    int seen = 0;
    for (int shot = 0; shot < 12 && seen == 0; ++shot) {
        const auto image = quickView()->quickWidget()->grabFramebuffer();
        const qreal ratio = qreal(image.width()) / quickView()->quickWidget()->width();
        for (int y = strip.top() * ratio; y <= strip.bottom() * ratio; ++y) {
            for (int x = strip.left() * ratio; x <= strip.right() * ratio; ++x) {
                if (image.valid(x, y)) {
                    const auto c = image.pixelColor(x, y);
                    seen += qAbs(c.red() - wanted.red()) < 40 && qAbs(c.green() - wanted.green()) < 40
                            && qAbs(c.blue() - wanted.blue()) < 40;
                }
            }
        }
        QTest::qWait(130);
    }
    const bool stillFocused = name->property("activeFocus").toBool();
    MessageBox::setNextAnswer(MessageBox::Discard);
    bridge()->editor()->cancel();
    QTRY_VERIFY(!bridge()->editor());
    if (!stillFocused) {
        QSKIP("The window lost the focus meanwhile");
    }
    QVERIFY2(seen > 0, "the caret of the new field is not drawn");
}

// "Show code" in the one-time password editor: the code of the secret being typed, nothing saved yet
void TestGuiModernUI::testTotpCodeBeforeSaving()
{
    openEditor(QStringLiteral("Demo Bank"));
    auto entry = m_dbWidget->currentSelectedEntry();
    QVERIFY(entry && !entry->hasTotp());
    auto editorItem = item("modernQuickEditor");
    QVERIFY(QMetaObject::invokeMethod(editorItem, "startTotpEdit"));
    auto secret = item("modernQuickEditorTotpSecret");
    auto code = item("modernQuickEditorTotpCode");
    auto error = item("modernQuickEditorTotpTestError");
    QVERIFY(secret && code && error);

    // Nothing is shown until asked for
    secret->setProperty("text", QStringLiteral("JBSWY3DPEHPK3PXP"));
    QVERIFY(!code->property("visible").toBool());
    QMetaObject::invokeMethod(item("modernQuickEditorTotpTest"), "clicked");
    QTRY_VERIFY(!code->property("text").toString().isEmpty());
    const auto settings =
        Totp::createSettings(QStringLiteral("JBSWY3DPEHPK3PXP"), Totp::DEFAULT_DIGITS, Totp::DEFAULT_STEP);
    auto expected = Totp::generateTotp(settings);
    auto shown = code->property("text").toString().remove(QLatin1Char(' '));
    if (shown != expected) {
        // The time step rolled over between the two
        expected = Totp::generateTotp(settings);
        QTRY_COMPARE(code->property("text").toString().remove(QLatin1Char(' ')), expected);
    }
    QVERIFY(!entry->hasTotp());

    // A wrong secret says so instead; an empty one asks for it
    secret->setProperty("text", QStringLiteral("not base32 !"));
    QTRY_VERIFY_WITH_TIMEOUT(!error->property("text").toString().isEmpty(), 3000);
    QVERIFY(code->property("text").toString().isEmpty());

    // Hidden again on request, and gone with the editor
    QMetaObject::invokeMethod(item("modernQuickEditorTotpTest"), "clicked");
    QTRY_VERIFY(error->property("text").toString().isEmpty());
    MessageBox::setNextAnswer(MessageBox::Discard);
    bridge()->editor()->cancel();
    QTRY_VERIFY(!bridge()->editor());
    QVERIFY(!entry->hasTotp());
}

// Every entry, in the details and in its editor, and every page: no password, protected attribute or
// one-time password secret of the database is a string of the scene (inputs being edited aside)
void TestGuiModernUI::testNoSecretReachesTheScene()
{
    QStringList secrets;
    QStringList titles;
    for (auto entry : m_dbWidget->database()->rootGroup()->entriesRecursive()) {
        titles << entry->title();
        if (entry->password().size() >= 6) {
            secrets << entry->password();
        }
        for (const auto& key : entry->attributes()->customKeys()) {
            if (entry->attributes()->isProtected(key) && entry->attributes()->value(key).size() >= 6) {
                secrets << entry->attributes()->value(key);
            }
        }
        if (const auto settings = entry->totpSettings()) {
            secrets << settings->key;
        }
    }
    secrets.removeDuplicates();
    QVERIFY(secrets.size() >= 5);
    auto clean = [&](const QString& where) {
        for (const auto& value : qmlStringValues(true)) {
            for (const auto& secret : secrets) {
                if (value.contains(secret)) {
                    qWarning() << "secret in the scene at" << where;
                    return false;
                }
            }
        }
        return true;
    };

    m_dbWidget->search(QStringLiteral("*"));
    QApplication::processEvents();
    for (const auto& title : titles) {
        if (rowOf(title) < 0) {
            continue;
        }
        selectEntry(title);
        QApplication::processEvents();
        QVERIFY2(clean(title), qPrintable(title));
        openEditor(title);
        QApplication::processEvents();
        QVERIFY2(clean(title + QStringLiteral(" (editor)")), qPrintable(title));
        bridge()->editor()->cancel();
        QTRY_VERIFY(!bridge()->editor());
    }
    bridge()->openReports();
    QTRY_COMPARE(bridge()->page(), QStringLiteral("reports"));
    QTest::qWait(200);
    QVERIFY(clean(QStringLiteral("reports")));
    bridge()->closePage();
}

void TestGuiModernUI::testActiveTagIsMarked()
{
    auto tags = bridge()->tagModel();
    int tagRow = -1;
    for (int row = 0; row < tags->rowCount(); ++row) {
        if (tags->index(row, 0).data(Qt::UserRole).toString() == QLatin1String("has:totp")) {
            tagRow = row;
        }
    }
    QVERIFY(tagRow >= 0);
    bridge()->activateTag(tagRow);
    QTRY_COMPARE(bridge()->activeTagRow(), tagRow);
    QTRY_VERIFY(item(QStringLiteral("modernQuickTag_%1").arg(tagRow))->property("selected").toBool());
    bridge()->showAllEntries();
    QTRY_VERIFY(bridge()->activeTagRow() != tagRow);
    QTRY_VERIFY(!item(QStringLiteral("modernQuickTag_%1").arg(tagRow))->property("selected").toBool());
}

// The Classic unlock opens on a search for expiring entries; here it becomes a notice over all entries
void TestGuiModernUI::testExpiringNoticeOnUnlock()
{
    // Off for the other tests (init()); this one is about that setting
    config()->set(Config::GUI_ShowExpiredEntriesOnDatabaseUnlock, true);
    emit m_dbWidget->requestSearch(QStringLiteral("is:expired-3"));
    QTRY_COMPARE(m_dbWidget->getCurrentSearch(), QStringLiteral("is:expired-3"));
    const int expiring = bridge()->entryModel()->rowCount();
    QVERIFY(expiring > 0);
    emit m_dbWidget->databaseUnlocked();
    QTRY_VERIFY(bridge()->allEntriesActive());
    QCOMPARE(bridge()->expiringCount(), expiring);
    QTRY_VERIFY(item("modernQuickExpiringNotice")->property("visible").toBool());

    bridge()->showExpiring();
    QTRY_COMPARE(m_dbWidget->getCurrentSearch(), QStringLiteral("is:expired-3"));
    QCOMPARE(bridge()->expiringCount(), 0);
    bridge()->showAllEntries();
    config()->set(Config::GUI_ShowExpiredEntriesOnDatabaseUnlock, false);
}

void TestGuiModernUI::testUndoAfterDelete()
{
    selectEntry(QStringLiteral("Forum"));
    QPointer<Entry> entry = m_dbWidget->currentSelectedEntry();
    QVERIFY(entry);
    QPointer<Group> home = entry->group();
    QCOMPARE(bridge()->recycledCount(), 0);
    m_dbWidget->database()->recycleEntry(entry);
    QVERIFY(entry && entry->group() != home);
    QTRY_COMPARE(bridge()->recycledCount(), 1);
    QTRY_VERIFY(item("modernQuickRecycleToast")->property("visible").toBool());
    bridge()->undoRecycle();
    QCOMPARE(entry->group(), home.data());
    QCOMPARE(bridge()->recycledCount(), 0);

    // Dismissed (or timed out), there is nothing left to undo
    m_dbWidget->database()->recycleEntry(entry);
    QTRY_COMPARE(bridge()->recycledCount(), 1);
    bridge()->dismissRecycled();
    bridge()->undoRecycle();
    QVERIFY(entry->group() != home);
}

// A database can carry its own look: kept in its custom data, applied to its view only
void TestGuiModernUI::testDatabaseHasItsOwnStyle()
{
    auto viewTheme = [this] {
        auto context = QQmlEngine::contextForObject(quickView()->rootItem());
        return context ? qobject_cast<ModernUI::QuickTheme*>(
                             context->contextProperty(QStringLiteral("theme")).value<QObject*>())
                       : nullptr;
    };
    auto shared = ModernUI::QuickDatabaseView::sharedTheme();
    QVERIFY(viewTheme() && viewTheme() != shared);
    QCOMPARE(viewTheme()->main().accent, shared->main().accent);
    const auto db = m_dbWidget->database();
    QVERIFY(!ModernUI::DatabaseStyle::read(db).isSet());

    bridge()->openAppearance();
    auto editor = bridge()->appearance();
    QVERIFY(editor && editor->databaseAvailable() && !editor->databaseScope());
    const auto applicationAccent = ModernUI::Appearance::current().accent;
    const auto other = applicationAccent == QLatin1String("violet") ? QStringLiteral("blue") : QStringLiteral("violet");

    // Only this database: the application's appearance stays as it was
    editor->setDatabaseScope(true);
    editor->setAccent(other);
    editor->setDensity(QStringLiteral("compact"));
    QCOMPARE(ModernUI::Appearance::current().accent, applicationAccent);
    const auto style = ModernUI::DatabaseStyle::read(db);
    QVERIFY(style.appearance.has_value());
    QCOMPARE(style.appearance->accent, other);
    QTRY_VERIFY(viewTheme()->main().accent != shared->main().accent);
    QVERIFY(viewTheme()->entryRowHeight() < shared->entryRowHeight());
    QVERIFY(db->isModified());

    // Its own light or dark
    const bool appDark = shared->dark();
    editor->setMode(appDark ? QStringLiteral("light") : QStringLiteral("dark"));
    QTRY_COMPARE(viewTheme()->dark(), !appDark);
    QCOMPARE(shared->dark(), appDark);

    // Removed: back to the application's
    editor->removeDatabaseStyle();
    QVERIFY(!ModernUI::DatabaseStyle::read(db).isSet());
    QTRY_COMPARE(viewTheme()->main().accent, shared->main().accent);
    QCOMPARE(viewTheme()->dark(), appDark);
    bridge()->closePage();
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
        selectEntry(QStringLiteral("Git Hosting"));
        QTest::qWait(300);
        QVERIFY(m_mainWindow->grab().save(QDir(dir).absoluteFilePath(QStringLiteral("quick-%1.png").arg(theme))));
        {
            // Entry context menu at the row, with the Tags submenu open
            auto list = item("modernQuickEntryList");
            QCursor::setPos(list ? list->mapToGlobal(QPointF(160, 470)).toPoint() : QPoint(400, 600));
            bridge()->showEntryContextMenu(rowOf(QStringLiteral("Git Hosting")));
            auto menu = quickView()->findChild<QObject*>(QStringLiteral("modernQuickContextMenu"));
            QTRY_VERIFY(menu && menu->property("opened").toBool());
            QTest::qWait(300);
            QVERIFY(
                m_mainWindow->grab().save(QDir(dir).absoluteFilePath(QStringLiteral("quick-menu-%1.png").arg(theme))));
            const auto tagsText = m_mainWindow->findChild<QMenu*>(QStringLiteral("menuTags"))->title().remove('&');
            const int count = menu->property("count").toInt();
            for (int i = 0; i < count; ++i) {
                QQuickItem* entryItem = nullptr;
                QMetaObject::invokeMethod(menu, "itemAt", Q_RETURN_ARG(QQuickItem*, entryItem), Q_ARG(int, i));
                if (entryItem && entryItem->property("text").toString() == tagsText) {
                    QMetaObject::invokeMethod(entryItem, "triggered");
                }
            }
            QTest::qWait(300);
            QVERIFY(m_mainWindow->grab().save(
                QDir(dir).absoluteFilePath(QStringLiteral("quick-menu-tags-%1.png").arg(theme))));
            QMetaObject::invokeMethod(menu, "close");
            QTRY_VERIFY(!menu->property("opened").toBool());
        }
        {
            // Two open databases: tabs in the top bar
            TemporaryFile second;
            QVERIFY(second.copyFromFile(QDir(KEEPASSX_TEST_DATA_DIR).absoluteFilePath("ModernUIDemo.kdbx")));
            m_mainWindow->openDatabase(second.fileName(), QStringLiteral("a"));
            QTRY_COMPARE(m_tabWidget->count(), 2);
            QTRY_VERIFY(!m_tabWidget->databaseWidgetFromIndex(1)->isLocked());
            QTest::qWait(500);
            QVERIFY(
                m_mainWindow->grab().save(QDir(dir).absoluteFilePath(QStringLiteral("quick-tabs-%1.png").arg(theme))));
            m_tabWidget->closeDatabaseTab(1);
            QTRY_COMPARE(m_tabWidget->count(), 1);
            auto generator = ModernUI::QuickGeneratorDialog::open(m_mainWindow.data());
            QTest::qWait(500);
            QVERIFY(generator->grab().save(
                QDir(dir).absoluteFilePath(QStringLiteral("quick-generator-window-%1.png").arg(theme))));
            generator->close();
            QTest::qWait(200);
        }

        emit clipboard() -> updateCountdown(70, QStringLiteral("Clearing the clipboard in 7 seconds…"));
        QTest::qWait(500);
        QVERIFY(m_mainWindow->grab().save(QDir(dir).absoluteFilePath(QStringLiteral("quick-toast-%1.png").arg(theme))));
        emit clipboard() -> updateCountdown(-1, QString());
        QTest::qWait(2200);

        bridge()->clearSearch();
        bridge()->openReports();
        QTRY_VERIFY(item("modernQuickReports"));
        QTest::qWait(400);
        QVERIFY(
            m_mainWindow->grab().save(QDir(dir).absoluteFilePath(QStringLiteral("quick-reports-%1.png").arg(theme))));
        item("modernQuickReports")->setProperty("tab", QStringLiteral("statistics"));
        QTest::qWait(300);
        QVERIFY(m_mainWindow->grab().save(
            QDir(dir).absoluteFilePath(QStringLiteral("quick-reports-statistics-%1.png").arg(theme))));
        bridge()->closePage();
        bridge()->openSettings();
        QTRY_VERIFY(item("modernQuickSettings"));
        QTest::qWait(400);
        QVERIFY(
            m_mainWindow->grab().save(QDir(dir).absoluteFilePath(QStringLiteral("quick-settings-%1.png").arg(theme))));
        {
            auto settingsFlick = item("modernQuickSettingsFlick");
            settingsFlick->setProperty(
                "contentY",
                item("modernQuickSettings_hideWindowOnCopy")
                        ->mapToItem(settingsFlick->property("contentItem").value<QQuickItem*>(), QPointF(0, 0))
                        .y()
                    - 200);
            QTest::qWait(300);
            QVERIFY(m_mainWindow->grab().save(
                QDir(dir).absoluteFilePath(QStringLiteral("quick-settings-2-%1.png").arg(theme))));
            // Not SSH Agent or KeeShare: they show the machine's socket path and the user name of the system
            for (const auto& settingsPage : {"security", "browser", "shortcuts"}) {
                QMetaObject::invokeMethod(item(QStringLiteral("modernQuickSettingsPage_%1").arg(settingsPage)),
                                          "clicked");
                QTest::qWait(300);
                QVERIFY(m_mainWindow->grab().save(
                    QDir(dir).absoluteFilePath(QStringLiteral("quick-settings-%1-%2.png").arg(settingsPage, theme))));
            }
        }
        bridge()->closePage();
        bridge()->openDatabaseSettings();
        QTRY_VERIFY(item("modernQuickDatabaseSettings"));
        QTest::qWait(400);
        QVERIFY(m_mainWindow->grab().save(
            QDir(dir).absoluteFilePath(QStringLiteral("quick-database-settings-%1.png").arg(theme))));
        {
            auto settingsFlick = item("modernQuickDatabaseSettingsFlick");
            settingsFlick->setProperty("contentY",
                                       settingsFlick->property("contentHeight").toReal() - settingsFlick->height());
            QTest::qWait(300);
            QVERIFY(m_mainWindow->grab().save(
                QDir(dir).absoluteFilePath(QStringLiteral("quick-database-settings-2-%1.png").arg(theme))));
            // Security tab: credentials (password being changed, additional protection shown), then the
            // advanced encryption settings
            item("modernQuickDatabaseSettings")->setProperty("tab", QStringLiteral("security"));
            QMetaObject::invokeMethod(item("modernQuickSecurityChange_password"), "clicked");
            QMetaObject::invokeMethod(item("modernQuickSecurityAdditional"), "clicked");
            settingsFlick->setProperty("contentY", 0);
            QTest::qWait(300);
            QVERIFY(m_mainWindow->grab().save(
                QDir(dir).absoluteFilePath(QStringLiteral("quick-database-security-%1.png").arg(theme))));
            item("modernQuickDatabaseSecurity")->setProperty("advanced", true);
            QTest::qWait(100);
            settingsFlick->setProperty("contentY",
                                       settingsFlick->property("contentHeight").toReal() - settingsFlick->height());
            QTest::qWait(300);
            QVERIFY(m_mainWindow->grab().save(
                QDir(dir).absoluteFilePath(QStringLiteral("quick-database-security-2-%1.png").arg(theme))));
        }
        bridge()->closePage();

        openEditor(QStringLiteral("Git Hosting"));
        QTest::qWait(400);
        QVERIFY(
            m_mainWindow->grab().save(QDir(dir).absoluteFilePath(QStringLiteral("quick-editor-%1.png").arg(theme))));
        QMetaObject::invokeMethod(item("modernQuickEditorGenerate"), "clicked");
        if (auto generatorPopup = item("modernQuickEditor")->findChild<QObject*>("modernQuickGenerator")) {
            generatorPopup->setProperty("advanced", true);
            QMetaObject::invokeMethod(generatorPopup, "regenerate");
            QTest::qWait(400);
            QVERIFY(m_mainWindow->grab().save(
                QDir(dir).absoluteFilePath(QStringLiteral("quick-generator-%1.png").arg(theme))));
            generatorPopup->setProperty("advanced", false);
            QMetaObject::invokeMethod(generatorPopup, "close");
            QTest::qWait(200);
        }
        QMetaObject::invokeMethod(item("modernQuickEditorCancel"), "clicked");
        QTRY_VERIFY(!bridge()->editor());

        // Advanced sections (SSH agent shown with a synthetic generated key; no real agent is contacted)
        config()->set(Config::SSHAgent_Enabled, true);
        config()->set(Config::SSHAgent_AuthSockOverride, QDir::temp().filePath("kpxc-test-no-agent.sock"));
        openEditor(QStringLiteral("Git Hosting"));
        bridge()->editor()->generateSshKey(QStringLiteral("Ed25519"), 256, QStringLiteral("demo@example"));
        item("modernQuickEditorSshType")->setProperty("value", QStringLiteral("attachment"));
        QMetaObject::invokeMethod(item("modernQuickEditor"), "startTotpEdit");
        item("modernQuickEditorTotpType")->setProperty("value", QStringLiteral("custom"));
        item("modernQuickEditorSshUseLifetime")->setProperty("checked", true);
        for (const auto& name : {"modernQuickEditorTotp", "modernQuickEditorSsh", "modernQuickEditorAdvanced"}) {
            item(name)->setProperty("expanded", true);
        }
        QTest::qWait(300);
        auto attachmentBox = item("modernQuickEditorSshAttachment");
        int index = -1;
        QMetaObject::invokeMethod(attachmentBox, "find", Q_RETURN_ARG(int, index), Q_ARG(QString, "id_ed25519"));
        attachmentBox->setProperty("currentIndex", index);
        QMetaObject::invokeMethod(item("modernQuickEditor"), "refreshSshKey", Q_ARG(QVariant, false));
        auto flick = item("modernQuickEditorFlick");
        const auto sshTop = item("modernQuickEditorTotp")->y();
        flick->setProperty("contentY", sshTop - 20);
        QTest::qWait(400);
        QVERIFY(m_mainWindow->grab().save(
            QDir(dir).absoluteFilePath(QStringLiteral("quick-editor-advanced-%1.png").arg(theme))));
        flick->setProperty("contentY", item("modernQuickEditorSsh")->y() + 380);
        QTest::qWait(300);
        QVERIFY(m_mainWindow->grab().save(
            QDir(dir).absoluteFilePath(QStringLiteral("quick-editor-advanced2-%1.png").arg(theme))));
        MessageBox::setNextAnswer(MessageBox::Discard);
        QMetaObject::invokeMethod(item("modernQuickEditorCancel"), "clicked");
        QTRY_VERIFY(!bridge()->editor());
        config()->set(Config::SSHAgent_Enabled, false);
        config()->set(Config::SSHAgent_AuthSockOverride, QString());

        openGroupEditor(m_dbWidget->database()->rootGroup()->children().first());
        item("modernQuickGroupEditorIconSection")->setProperty("expanded", true);
        QTest::qWait(400);
        QVERIFY(m_mainWindow->grab().save(
            QDir(dir).absoluteFilePath(QStringLiteral("quick-group-editor-%1.png").arg(theme))));
        QMetaObject::invokeMethod(item("modernQuickGroupEditorCancel"), "clicked");
        QTRY_VERIFY(!bridge()->groupEditor());

        // Tags with their own colors, the chips of the selected entry and the tag menu
        {
            auto db = m_dbWidget->database();
            const QStringList palette{QStringLiteral("#0090ff"), QStringLiteral("#46a758"), QStringLiteral("#e5484d")};
            const auto tags = db->tagList();
            for (int i = 0; i < tags.size() && i < palette.size(); ++i) {
                bridge()->setTagColor(tags.at(i), palette.at(i));
            }
            for (auto entry : db->rootGroup()->entriesRecursive()) {
                if (entry->tagList().size() >= 2) {
                    selectEntry(entry->title());
                    break;
                }
            }
            int row = -1;
            for (int i = 0; i < bridge()->tagModel()->rowCount() && row < 0; ++i) {
                if (bridge()->tagKind(i) == QLatin1String("tag")) {
                    row = i;
                }
            }
            auto menu = quickView()->rootItem()->findChild<QObject*>("modernQuickTagMenu");
            const auto rowName = QStringLiteral("modernQuickTag_%1").arg(row);
            if (menu && row >= 0 && item(rowName)) {
                QMetaObject::invokeMethod(menu,
                                          "openFor",
                                          Q_ARG(QVariant, row),
                                          Q_ARG(QVariant, bridge()->tagModel()->index(row, 0).data()),
                                          Q_ARG(QVariant, QVariant::fromValue<QObject*>(item(rowName))),
                                          Q_ARG(QVariant, QPointF(120, 10)));
            }
            QTest::qWait(400);
            QVERIFY(
                m_mainWindow->grab().save(QDir(dir).absoluteFilePath(QStringLiteral("quick-tags-%1.png").arg(theme))));
            if (menu) {
                QMetaObject::invokeMethod(menu, "close");
            }
        }

        bridge()->openAppearance();
        QTRY_VERIFY(item("modernQuickAppearance"));
        QTest::qWait(400);
        QVERIFY(m_mainWindow->grab().save(
            QDir(dir).absoluteFilePath(QStringLiteral("quick-appearance-%1.png").arg(theme))));
        {
            auto flick = item("modernQuickAppearanceFlick");
            flick->setProperty("contentY", 330);
            QTest::qWait(300);
            QVERIFY(m_mainWindow->grab().save(
                QDir(dir).absoluteFilePath(QStringLiteral("quick-appearance-2-%1.png").arg(theme))));
            bridge()->appearance()->generate(QColor("#3d7bd9"), 0.5);
            item("modernQuickAppearanceCustomize")->setProperty("expanded", true);
            QTest::qWait(300);
            flick->setProperty("contentY", flick->property("contentHeight").toReal() - flick->height() - 420);
            QTest::qWait(300);
            QVERIFY(m_mainWindow->grab().save(
                QDir(dir).absoluteFilePath(QStringLiteral("quick-appearance-3-%1.png").arg(theme))));
            bridge()->appearance()->resetToDefaults();
        }
        bridge()->closePage();
    }
}

void TestGuiModernUI::testStartScreenWithNoDatabase()
{
    auto chrome = m_mainWindow->findChild<ModernUI::QuickChrome*>();
    QVERIFY(chrome);
    auto start = m_mainWindow->findChild<ModernUI::QuickStartScreen*>();
    QVERIFY(start);
    auto panel = m_mainWindow->findChild<QWidget*>(QStringLiteral("modernQuickStart"));
    QVERIFY(panel);
    QVERIFY(!panel->isVisible());

    // A single database has its tab too, with the close button
    QCOMPARE(chrome->tabs().size(), 1);
    const auto path = m_dbFile.fileName();
    m_dbWidget->database()->markAsClean();
    chrome->closeTab(0);
    QTRY_COMPARE(m_tabWidget->count(), 0);
    m_dbWidget = nullptr;

    // No database: the start page, with the database just closed in the recent list
    QTRY_VERIFY(panel->isVisible());
    auto recentPaths = [start] {
        QStringList paths;
        for (const auto& item : start->recent()) {
            paths << item.toMap().value(QStringLiteral("path")).toString();
        }
        return paths;
    };
    QTRY_VERIFY(recentPaths().contains(path));

    // A path that is not in the list is never opened
    start->openRecent(QStringLiteral("/not/in/the/list.kdbx"));
    QApplication::processEvents();
    QCOMPARE(m_tabWidget->count(), 0);

    // Forgetting only edits the list
    start->forgetRecent(path);
    QTRY_VERIFY(!recentPaths().contains(path));
    QVERIFY(QFile::exists(path));
    start->openRecent(path);
    QApplication::processEvents();
    QCOMPARE(m_tabWidget->count(), 0);

    // Opening from the list goes through the standard welcome page
    auto all = config()->get(Config::LastDatabases).toStringList();
    all.prepend(path);
    config()->set(Config::LastDatabases, all);
    QTRY_VERIFY(recentPaths().contains(path));
    start->openRecent(path);
    QTRY_COMPARE(m_tabWidget->count(), 1);
    QTRY_VERIFY(!panel->isVisible());
}

// The database password is typed into a SecretInput: QML has no way to read it, and the hidden standard
// field (which does the unlocking) follows it both ways.
void TestGuiModernUI::testUnlockPasswordStaysOutOfQml()
{
    QVERIFY(m_dbWidget->lock());
    QTRY_VERIFY(m_dbWidget->isLocked());
    auto panel = m_dbWidget->findChild<ModernUI::QuickPanel*>(QStringLiteral("modernQuickUnlock"));
    QVERIFY(panel);
    QTRY_VERIFY(panel->isVisible());
    auto input = qobject_cast<ModernUI::SecretInput*>(findItem(panel->rootItem(), "modernQuickUnlockPassword"));
    QVERIFY(input);
    auto standard = m_dbWidget->findChild<PasswordWidget*>(QStringLiteral("editPassword"));
    QVERIFY(standard);

    input->forceActiveFocus();
    for (const auto c : QStringLiteral("wrong horse")) {
        QKeyEvent press(QEvent::KeyPress, 0, Qt::NoModifier, QString(c));
        QCoreApplication::sendEvent(input, &press);
    }
    QCOMPARE(input->length(), 11);
    QCOMPARE(standard->text(), QStringLiteral("wrong horse"));

    // No property or invokable method of the item gives the text
    QVERIFY(!input->property("text").isValid());
    QVERIFY(!input->property("secret").isValid());
    const auto meta = input->metaObject();
    for (int i = 0; i < meta->propertyCount(); ++i) {
        const auto value = meta->property(i).read(input);
        if (value.typeId() == QMetaType::QString) {
            QVERIFY2(!value.toString().contains(QStringLiteral("horse")), meta->property(i).name());
        }
    }
    for (int i = QQuickPaintedItem::staticMetaObject.methodCount(); i < meta->methodCount(); ++i) {
        const auto method = meta->method(i);
        QVERIFY2(method.returnType() == QMetaType::Void, method.methodSignature().constData());
        QVERIFY2(method.parameterCount() == 0, method.methodSignature().constData());
    }
    // Nor do input methods get it, and copy and cut are refused
    QVERIFY(input->inputMethodQuery(Qt::ImSurroundingText).toString().isEmpty());
    QVERIFY(input->inputMethodQuery(Qt::ImCurrentSelection).toString().isEmpty());
    QApplication::clipboard()->setText(QStringLiteral("untouched"));
    input->selectAll();
    for (const auto key : {Qt::Key_C, Qt::Key_X}) {
        QKeyEvent press(QEvent::KeyPress, key, Qt::ControlModifier);
        QCoreApplication::sendEvent(input, &press);
    }
    QCOMPARE(QApplication::clipboard()->text(), QStringLiteral("untouched"));
    QCOMPARE(input->length(), 11);

    // The standard field clearing itself (after unlocking, on its hide timer) clears the input
    standard->clear();
    QTRY_COMPARE(input->length(), 0);

    // Unlocking with what was typed
    for (const auto c : QStringLiteral("a")) {
        QKeyEvent press(QEvent::KeyPress, 0, Qt::NoModifier, QString(c));
        QCoreApplication::sendEvent(input, &press);
    }
    QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
    QCoreApplication::sendEvent(input, &enter);
    QTRY_VERIFY_WITH_TIMEOUT(!m_dbWidget->isLocked(), 15000);
    QTRY_COMPARE(input->length(), 0);
}

// Theme studio: the mock-up beside the appearance settings leads to the setting that styles the part clicked
void TestGuiModernUI::testThemeStudioLeadsToSettings()
{
    bridge()->openAppearance();
    QTRY_VERIFY(item("modernQuickAppearance"));
    auto page = item("modernQuickAppearance");
    if (!page->property("wide").toBool()) {
        QSKIP("The window is too narrow here for the two panes");
    }
    auto studio = item("modernQuickAppearanceStudio");
    QVERIFY(studio && studio->isVisible());
    auto mock = item("modernQuickAppearanceMock");
    QVERIFY(mock);
    QVERIFY(mock->property("interactive").toBool());

    // A part styled by an area color opens "Customize colors" and points at that area
    auto customize = item("modernQuickAppearanceCustomize");
    QVERIFY(customize);
    QVERIFY(!customize->property("expanded").toBool());
    QMetaObject::invokeMethod(mock, "picked", Q_ARG(QString, QStringLiteral("area:sidebar")));
    QTRY_VERIFY(customize->property("expanded").toBool());
    QCOMPARE(page->property("flash").toString(), QStringLiteral("area:sidebar"));
    auto flick = item("modernQuickAppearanceFlick");
    QVERIFY(flick);
    QTRY_VERIFY(flick->property("contentY").toReal() > 0);

    // The other scene shows an entry being edited, with the same sample data
    QMetaObject::invokeMethod(
        item("modernQuickAppearanceScene"), "activated", Q_ARG(QString, QStringLiteral("editor")));
    QTRY_COMPARE(mock->property("scene").toString(), QStringLiteral("editor"));

    QMetaObject::invokeMethod(item("modernQuickAppearanceDone"), "clicked");
    QTRY_VERIFY(!item("modernQuickAppearance"));
}

// An icon name with no file draws nothing, silently: every name the QML files use must exist
void TestGuiModernUI::testEveryIconExists()
{
    QDir sources(QStringLiteral(":/modernquick"));
    const auto files = sources.entryList({QStringLiteral("*.qml")});
    QVERIFY(files.size() > 20);
    const QRegularExpression quoted(QStringLiteral("\"([a-z0-9-]+)\""));
    const QRegularExpression iconName(QStringLiteral("\\biconName:\\s*(.*)$"));
    const QRegularExpression plainName(QStringLiteral("(?<![A-Za-z.])name:\\s*([^;}]*)"));
    int checked = 0;
    for (const auto& fileName : files) {
        QFile file(sources.filePath(fileName));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto lines = QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'));
        int iconBlock = 0;
        for (const auto& line : lines) {
            QStringList expressions;
            if (const auto match = iconName.match(line); match.hasMatch()) {
                expressions << match.captured(1);
            }
            // ModernIcon { name: ... }, on one line or over the next few
            if (line.contains(QStringLiteral("ModernIcon {"))) {
                iconBlock = 8;
            }
            if (iconBlock > 0) {
                if (const auto match = plainName.match(line); match.hasMatch()) {
                    expressions << match.captured(1);
                    iconBlock = 0;
                } else if (--iconBlock > 0 && line.trimmed() == QLatin1String("}")) {
                    iconBlock = 0;
                }
            }
            for (const auto& expression : expressions) {
                auto names = quoted.globalMatch(expression);
                while (names.hasNext()) {
                    const auto icon = names.next().captured(1);
                    ++checked;
                    QVERIFY2(QFile::exists(QStringLiteral(":/modernui/icons/%1.svg").arg(icon)),
                             qPrintable(QStringLiteral("%1: icon \"%2\" has no file").arg(fileName, icon)));
                }
            }
        }
    }
    QVERIFY(checked > 100);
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
