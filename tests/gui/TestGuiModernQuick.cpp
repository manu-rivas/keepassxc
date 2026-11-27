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

// Modern UI (fork addition): tests of the experimental Qt Quick renderer ("modern-quick" interface mode).
// Built only with -DKPXC_FEATURE_MODERNUI_QUICK=ON.

#include <QApplication>
#include <QDir>
#include <QItemSelectionModel>
#include <QJSValue>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QTimer>
#include <QMetaProperty>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWidget>
#include <QSignalSpy>
#include <QSplitter>
#include <QStackedWidget>
#include <QTabBar>
#include <QTemporaryDir>
#include <QTest>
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
#include "gui-modernui/quick/QuickDatabaseView.h"
#include "gui-modernui/quick/QuickEntryEditor.h"
#include "gui-modernui/quick/QuickGroupEditor.h"
#include "gui-modernui/quick/QuickPanel.h"
#include "gui-modernui/quick/QuickTheme.h"
#include "gui-modernui/quick/QuickThemeEditor.h"
#include "gui-modernui/quick/QuickTopBar.h"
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
#include "gui/SearchWidget.h"
#include "keeshare/KeeShare.h"
#include "keys/CompositeKey.h"
#include "keys/FileKey.h"
#include "keys/PasswordKey.h"
#include "gui/entry/EntryView.h"
#include "gui/group/GroupModel.h"
#include "gui/group/GroupView.h"
#include "sshagent/KeeAgentSettings.h"
#include "util/TemporaryFile.h"

using ModernUI::Appearance;
using ModernUI::ColorRole;
using ModernUI::QuickBridge;

class TestGuiModernQuick : public QObject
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

void TestGuiModernQuick::initTestCase()
{
    QVERIFY(Crypto::init());
    Config::createConfigFromFile(TemporaryFile::createTempConfigFile(), {});
    QLocale::setDefault(QLocale::c());
    Application::bootstrap();

    QVERIFY(ModernUI::isQuickAvailable());
    ModernUI::StartupResult result;
    QVERIFY(ModernUI::resolveStartupMode(QStringLiteral("modern-quick"), result));
    QVERIFY(ModernUI::currentMode() == ModernUI::InterfaceMode::ModernQuick);

    m_mainWindow.reset(new MainWindow());
    m_tabWidget = m_mainWindow->findChild<DatabaseTabWidget*>("tabWidget");
    m_mainWindow->resize(1280, 800);
    m_mainWindow->show();
}

void TestGuiModernQuick::init()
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

void TestGuiModernQuick::cleanup()
{
    if (m_dbWidget) {
        m_dbWidget->database()->markAsClean();
    }
    QVERIFY(m_tabWidget->closeAllDatabaseTabs());
    QApplication::processEvents();
    m_dbFile.remove();
}

void TestGuiModernQuick::cleanupTestCase()
{
    m_mainWindow.reset();
}

ModernUI::QuickDatabaseView* TestGuiModernQuick::quickView() const
{
    return m_dbWidget->findChild<ModernUI::QuickDatabaseView*>("modernQuickView");
}

QuickBridge* TestGuiModernQuick::bridge() const
{
    auto view = quickView();
    return view ? view->bridge() : nullptr;
}

QQuickItem* TestGuiModernQuick::findItem(QQuickItem* from, const QString& objectName)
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

QQuickItem* TestGuiModernQuick::item(const QString& objectName) const
{
    auto view = quickView();
    return view ? findItem(view->rootItem(), objectName) : nullptr;
}

// The input inside an EditRow of the entry editor
QQuickItem* TestGuiModernQuick::editorInput(const QString& rowName) const
{
    auto row = item(rowName);
    return row ? row->property("input").value<QQuickItem*>() : nullptr;
}

void TestGuiModernQuick::openEditor(const QString& title)
{
    selectEntry(title);
    QVERIFY(m_dbWidget->currentSelectedEntry());
    // The standard edit action is redirected to the Qt Quick editor in the details column
    m_dbWidget->switchToEntryEdit();
    QTRY_VERIFY(bridge()->editor());
    QTRY_VERIFY(item("modernQuickEditor"));
    QCOMPARE(m_dbWidget->currentMode(), DatabaseWidget::Mode::ViewMode);
}

int TestGuiModernQuick::rowOf(const QString& title) const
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

void TestGuiModernQuick::selectEntry(const QString& title)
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
QStringList TestGuiModernQuick::qmlStringValues(bool skipTextInputs) const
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

void TestGuiModernQuick::testQuickViewInstalled()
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

    // The Widgets columns stay as the fallback but are hidden; the Classic views remain the data source
    auto splitter = databaseView->findChild<QSplitter*>(QString(), Qt::FindDirectChildrenOnly);
    QVERIFY(splitter);
    QVERIFY(!splitter->isVisible());
    QCOMPARE(bridge()->groupModel(), m_dbWidget->groupView()->model());
    QCOMPARE(bridge()->groupSelectionModel(), m_dbWidget->groupView()->selectionModel());
    QCOMPARE(bridge()->entryModel()->rowCount(), m_dbWidget->entryView()->model()->rowCount());
    QCOMPARE(bridge()->databaseName(), m_dbWidget->displayName());
}

void TestGuiModernQuick::testSelectionIsShared()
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

void TestGuiModernQuick::testClickSelectsEntry()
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

void TestGuiModernQuick::testGroupSelectionIsShared()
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

void TestGuiModernQuick::testSecretsNeverExposedToQml()
{
    selectEntry(QStringLiteral("Demo Bank"));
    auto entry = m_dbWidget->currentSelectedEntry();
    QVERIFY(entry);
    const auto password = entry->password();
    QVERIFY(!password.isEmpty());

    auto secret = item("modernQuickPassword");
    QVERIFY(secret);
    for (bool revealed : {false, true}) {
        secret->setProperty("revealed", revealed);
        QApplication::processEvents();
        for (const auto& value : qmlStringValues()) {
            QVERIFY2(!value.contains(password), "password reachable from QML");
        }
    }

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

void TestGuiModernQuick::testSecretTextMasksByDefault()
{
    selectEntry(QStringLiteral("Demo Bank"));
    auto secret = qobject_cast<ModernUI::SecretText*>(item("modernQuickPassword"));
    QVERIFY(secret);
    QVERIFY(!secret->revealed());
    secret->setRevealed(true);
    QVERIFY(secret->revealed());
    // Moving to another entry hides the password again
    selectEntry(QStringLiteral("Git Hosting"));
    QTRY_VERIFY(!secret->revealed());
    // Reveal is offered only when the preview panel setting allows it
    QCOMPARE(bridge()->passwordRevealAllowed(), !config()->get(Config::Security_HidePasswordPreviewPanel).toBool());
}

void TestGuiModernQuick::testCopyToast()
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

void TestGuiModernQuick::testLockClearsDetails()
{
    selectEntry(QStringLiteral("Demo Bank"));
    QVERIFY(bridge()->hasEntry());
    QVERIFY(m_dbWidget->lock());
    QTRY_VERIFY(m_dbWidget->isLocked());
    QTRY_VERIFY(!bridge()->hasEntry());
    QVERIFY(bridge()->entryTitle().isEmpty());
    QVERIFY(bridge()->secretValue(QuickBridge::Secret::Password).isEmpty());
}

void TestGuiModernQuick::testThemeFollowsApplicationTheme()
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

void TestGuiModernQuick::testEditorOpensForEditAndNew()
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

void TestGuiModernQuick::testEditorSave()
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

void TestGuiModernQuick::testEditorMultilineFields()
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
    QVERIFY(!qmlStringValues(true).join(QStringLiteral("|")).contains(QStringLiteral("synthetic-line")));
    secretRow->setProperty("revealed", true);
    QTRY_VERIFY(secretInput->isVisible());
    QCOMPARE(secretInput->property("text").toString(), secret);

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

void TestGuiModernQuick::testEditorCreatesEntry()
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

void TestGuiModernQuick::testEditorValidation()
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

void TestGuiModernQuick::testEditorSecretsOnlyInInputs()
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

void TestGuiModernQuick::testEditorClosesOnLock()
{
    openEditor(QStringLiteral("Demo Bank"));
    // Unsaved edits are dropped when the database locks; the database itself is not changed
    item("modernQuickEditorTitle")->setProperty("text", QStringLiteral("Unsaved"));
    bridge()->editor()->setModified(true);
    QVERIFY(m_dbWidget->lock());
    QTRY_VERIFY(m_dbWidget->isLocked());
    QTRY_VERIFY(!bridge()->editor());
    QTRY_VERIFY(!item("modernQuickEditor"));
}

void TestGuiModernQuick::openGroupEditor(Group* group)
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
QVariantMap TestGuiModernQuick::editorForm() const
{
    QVariant form;
    QMetaObject::invokeMethod(item("modernQuickEditor"), "form", Q_RETURN_ARG(QVariant, form));
    return form.value<QJSValue>().toVariant().toMap();
}

bool TestGuiModernQuick::saveEditor()
{
    QVariant saved;
    QMetaObject::invokeMethod(item("modernQuickEditor"), "save", Q_RETURN_ARG(QVariant, saved));
    if (!saved.toBool() && bridge()->editor()) {
        qWarning("save refused: %s", qPrintable(bridge()->editor()->error()));
    }
    return saved.toBool();
}

void TestGuiModernQuick::testEditorIconAutoTypeAndReports()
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

void TestGuiModernQuick::testEditorBrowserOptions()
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

void TestGuiModernQuick::testEditorAttachments()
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

void TestGuiModernQuick::testEditorHistoryRestoreAndDelete()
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

void TestGuiModernQuick::testSelectionWhileEditingAsks()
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

void TestGuiModernQuick::testPasswordGenerator()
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

void TestGuiModernQuick::testEditorTotpSetup()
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

void TestGuiModernQuick::testEditorSshAgent()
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

void TestGuiModernQuick::testEditorColorsAndPluginData()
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

void TestGuiModernQuick::testEditorPasskey()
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

void TestGuiModernQuick::testGroupEditorEdit()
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

void TestGuiModernQuick::testGroupEditorPropertiesAndPluginData()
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

void TestGuiModernQuick::testGroupEditorCreate()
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

void TestGuiModernQuick::testGroupEditorCloneCancel()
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

void TestGuiModernQuick::testSidebarGroupIconRefresh()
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

void TestGuiModernQuick::testGroupEditorIconToChildren()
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

void TestGuiModernQuick::testTopBarActionsAndSearch()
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
    QTRY_VERIFY(panel->rootItem()->isVisible());
    QVERIFY(findItem(panel->rootItem(), QStringLiteral("modernQuickTopBar_actionEntryNew"))->isVisible());

    // New Entry triggers the existing action, which opens the QML editor
    chrome->trigger(QStringLiteral("actionEntryNew"));
    QTRY_VERIFY(bridge()->editor());
    QVERIFY(bridge()->editor()->creating());
    QMetaObject::invokeMethod(item("modernQuickEditorCancel"), "clicked");
    QTRY_VERIFY(!bridge()->editor());

    // Typing in the QML field searches through the existing SearchWidget
    auto searchInput = findItem(panel->rootItem(), QStringLiteral("modernQuickSearch"));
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

void TestGuiModernQuick::testTopBarTabs()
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

void TestGuiModernQuick::testStandaloneGenerator()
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
    QTest::qWaitForWindowActive(m_mainWindow.data(), 2000);
}

void TestGuiModernQuick::testMenuActionsOpenQuickPages()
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
    QTest::qWaitForWindowActive(m_mainWindow.data(), 2000);
}

void TestGuiModernQuick::testReports()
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

void TestGuiModernQuick::testDatabaseSettings()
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

void TestGuiModernQuick::openSecuritySettings()
{
    bridge()->openDatabaseSettings();
    QTRY_VERIFY(item("modernQuickDatabaseSettings"));
    item("modernQuickDatabaseSettings")->setProperty("tab", QStringLiteral("security"));
    QTRY_VERIFY(item("modernQuickDatabaseSecurity")->isVisible());
}

bool TestGuiModernQuick::saveDatabaseSettings()
{
    QMetaObject::invokeMethod(item("modernQuickDatabaseSettingsSave"), "clicked");
    QApplication::processEvents();
    return bridge()->page().isEmpty();
}

// Answers the next QMessageBox that the standard pages build themselves (not through MessageBox); the text of
// the answered box is stored in the returned string
QSharedPointer<QString> TestGuiModernQuick::answerMessageBox(QMessageBox::ButtonRole role)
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

void TestGuiModernQuick::testDatabaseCredentials()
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

void TestGuiModernQuick::testDatabaseCredentialsWarnings()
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

void TestGuiModernQuick::testDatabaseEncryption()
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

void TestGuiModernQuick::testApplicationSettings()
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

void TestGuiModernQuick::testApplicationSettingsPages()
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
    QCOMPARE(pages,
             QStringList({"general", "security", "browser", "ssh", "keeshare", "shortcuts"}));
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

void TestGuiModernQuick::testContextMenus()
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

void TestGuiModernQuick::testDeleteToRecycleBin()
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

void TestGuiModernQuick::testEntryColorsInList()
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
    QTRY_COMPARE(model->index(rowOf(QStringLiteral("Demo Bank")), 0).data(textRole).toString(), QStringLiteral("#aa0000"));
    QCOMPARE(model->index(rowOf(QStringLiteral("Demo Bank")), 0).data(backgroundRole).toString(), QStringLiteral("#ffee00"));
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
    QTRY_COMPARE(model->index(rowOf(QStringLiteral("Mastodon")), 0).data(textRole).toString(), QStringLiteral("#8b4513"));
}

void TestGuiModernQuick::testGroupExpansionPersisted()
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

void TestGuiModernQuick::testMoveEntryToGroup()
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
    QVERIFY(bridge()->moveEntryToGroup(row, model->index(target)));
    QTRY_COMPARE(entry->group(), target);
    QVERIFY(!bridge()->moveEntryToGroup(-1, model->index(target)));
    QVERIFY(!bridge()->moveEntryToGroup(row, QModelIndex()));
}

void TestGuiModernQuick::testTypeAheadAndKeyboard()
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

void TestGuiModernQuick::testSharedEngineAcrossTabs()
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

void TestGuiModernQuick::testThemeFileRoundTrip()
{
    auto appearance = Appearance::defaults();
    appearance.accent = QStringLiteral("#336699");
    appearance.density = ModernUI::Density::Compact;
    appearance.corners = ModernUI::Corners::Round;
    appearance.avatarStyle = ModernUI::AvatarStyle::Icons;
    appearance.showSecondaryLine = false;
    appearance.setPanelColor(ColorRole::Sidebar, false, QColor("#eef2f8"));
    appearance.setPanelColor(ColorRole::Details, true, QColor("#101820"));
    appearance.customStyleSheet = QStringLiteral("QWidget { color: red; }");

    const auto data = appearance.toThemeFile(QStringLiteral("  Ocean\nBlue  "));
    QVERIFY(data.size() < Appearance::MaxThemeFileSize);
    // The style sheet is never part of a theme file
    QVERIFY(!data.contains("QWidget"));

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
    // Loading keeps the current style sheet instead
    QCOMPARE(loaded->customStyleSheet, Appearance::current().customStyleSheet);
}

void TestGuiModernQuick::testThemeFileRejectsInvalidData()
{
    QString error;
    QVERIFY(!Appearance::fromThemeFile("not json", nullptr, &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(!Appearance::fromThemeFile(R"({"format":"something-else","version":1})"));
    QVERIFY(!Appearance::fromThemeFile(R"({"format":"keepassxc-modern-theme","version":99})"));
    QVERIFY(!Appearance::fromThemeFile(R"(["keepassxc-modern-theme"])"));
    QByteArray huge(Appearance::MaxThemeFileSize + 1, ' ');
    QVERIFY(!Appearance::fromThemeFile(huge, nullptr, &error));

    // Values outside the allowed forms are ignored; a style sheet key has no effect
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
    QCOMPARE(loaded->customStyleSheet, Appearance::current().customStyleSheet);
    QCOMPARE(loaded->colorsLight.size(), 1);
    QCOMPARE(loaded->panelColor(ColorRole::Details, false), QColor("#fafafa"));
}

void TestGuiModernQuick::testGeneratedPalettesAreReadable()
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

void TestGuiModernQuick::testAppearancePage()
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
    QCOMPARE(config()->get(Config::GUI_ApplicationTheme).toString(), other);
    QCOMPARE(editor->mode(), other);
    QCOMPARE(editor->editingDark(), other == QLatin1String("dark"));
    QTRY_VERIFY(item(QStringLiteral("modernQuickAppearanceMode_%1").arg(other))->property("selected").toBool());

    // Reset keeps the custom style sheet
    auto withSheet = Appearance::current();
    withSheet.customStyleSheet = QStringLiteral("QWidget {}");
    withSheet.save();
    QMetaObject::invokeMethod(item("modernQuickAppearanceReset"), "clicked");
    QCOMPARE(Appearance::current().density, Appearance::defaults().density);
    QCOMPARE(Appearance::current().customStyleSheet, QStringLiteral("QWidget {}"));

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

void TestGuiModernQuick::testTagColorsAndStyle()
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
    QTRY_COMPARE(ModernUI::QuickDatabaseView::sharedTheme()->property("tagStyle").toString(), QStringLiteral("outline"));
    const auto file = Appearance::current().toThemeFile(QStringLiteral("Tags"));
    auto loaded = Appearance::fromThemeFile(file);
    QVERIFY(loaded);
    QCOMPARE(loaded->tagStyle, ModernUI::TagStyle::Outline);
    QCOMPARE(loaded->tagTint, ModernUI::TagTint::Accent);
    editor->resetToDefaults();
    QCOMPARE(Appearance::current().tagStyle, ModernUI::TagStyle::Subtle);
    bridge()->closePage();
}

void TestGuiModernQuick::testScreenshots()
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
                QVERIFY(m_mainWindow->grab().save(QDir(dir).absoluteFilePath(
                    QStringLiteral("quick-settings-%1-%2.png").arg(settingsPage, theme))));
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
            QVERIFY(m_mainWindow->grab().save(QDir(dir).absoluteFilePath(QStringLiteral("quick-tags-%1.png").arg(theme))));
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

int main(int argc, char* argv[])
{
    Application app(argc, argv);
    app.setApplicationName("KeePassXC");
    app.setApplicationVersion(KEEPASSXC_VERSION);
    app.setQuitOnLastWindowClosed(false);
    app.applyTheme();
    TestGuiModernQuick tc;
    QTEST_SET_MAIN_SOURCE_PATH
    return QTest::qExec(&tc, argc, argv);
}
#include "TestGuiModernQuick.moc"
