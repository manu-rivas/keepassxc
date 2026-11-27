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
#include <QJsonDocument>
#include <QJsonObject>
#include <QMenu>
#include <QMetaProperty>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWidget>
#include <QSignalSpy>
#include <QSplitter>
#include <QTest>

#include "config-keepassx-tests.h"
#include "core/Config.h"
#include "core/Entry.h"
#include "core/Group.h"
#include "core/Metadata.h"
#include "core/Totp.h"
#include "crypto/Crypto.h"
#include "gui-modernui/InterfaceMode.h"
#include "gui-modernui/quick/QuickBridge.h"
#include "gui-modernui/quick/QuickDatabaseView.h"
#include "gui-modernui/quick/QuickEntryEditor.h"
#include "gui-modernui/quick/QuickTheme.h"
#include "gui-modernui/quick/QuickThemeEditor.h"
#include "gui-modernui/quick/SecretText.h"
#include "gui-modernui/theme/Appearance.h"
#include "gui-modernui/theme/Theme.h"
#include "gui-modernui/views/DatabaseView.h"
#include "gui/Application.h"
#include "gui/Clipboard.h"
#include "gui/DatabaseTabWidget.h"
#include "gui/DatabaseWidget.h"
#include "gui/MainWindow.h"
#include "gui/MessageBox.h"
#include "gui/entry/EntryView.h"
#include "gui/group/GroupModel.h"
#include "gui/group/GroupView.h"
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
    void testEditorCreatesEntry();
    void testEditorValidation();
    void testEditorSecretsOnlyInInputs();
    void testEditorClosesOnLock();
    void testContextMenus();
    void testGroupExpansionPersisted();
    void testMoveEntryToGroup();
    void testTypeAheadAndKeyboard();
    void testSharedEngineAcrossTabs();
    void testThemeFileRoundTrip();
    void testThemeFileRejectsInvalidData();
    void testGeneratedPalettesAreReadable();
    void testThemeEditorDialog();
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
    if (auto child = from->findChild<QQuickItem*>(objectName)) {
        return child;
    }
    // Delegates (Repeater, ListView) are visual children, not necessarily QObject children
    for (auto child : from->childItems()) {
        if (auto found = findItem(child, objectName)) {
            return found;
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
        if (skipTextInputs && object->inherits("QQuickTextInput")) {
            return;
        }
        const auto meta = object->metaObject();
        for (int i = 0; i < meta->propertyCount(); ++i) {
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
    // group/<view key>/<uuid>: the key keeps icons of different open databases apart in the shared engine
    const auto icon = bridge()->groupIcon(model->index(group));
    QVERIFY2(icon.startsWith(QStringLiteral("group/")), qPrintable(icon));
    QVERIFY2(icon.endsWith(QStringLiteral("/") + group->uuidToHex()), qPrintable(icon));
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

void TestGuiModernQuick::testContextMenus()
{
    selectEntry(QStringLiteral("Git Hosting"));
    const int row = rowOf(QStringLiteral("Demo Bank"));
    QSignalSpy entrySpy(m_dbWidget, &DatabaseWidget::entryContextMenuRequested);
    // Right-click selects the row and opens the standard entry menu (MainWindow::showEntryContextMenu)
    bridge()->showEntryContextMenu(row);
    QCOMPARE(entrySpy.count(), 1);
    QCOMPARE(m_dbWidget->currentSelectedEntry()->title(), QStringLiteral("Demo Bank"));
    QTRY_VERIFY(QApplication::activePopupWidget());
    QApplication::activePopupWidget()->close();
    QTRY_VERIFY(!QApplication::activePopupWidget());

    auto model = qobject_cast<GroupModel*>(bridge()->groupModel());
    auto group = m_dbWidget->database()->rootGroup()->children().first();
    QSignalSpy groupSpy(m_dbWidget, &DatabaseWidget::groupContextMenuRequested);
    bridge()->showGroupContextMenu(model->index(group));
    QCOMPARE(groupSpy.count(), 1);
    QTRY_COMPARE(m_dbWidget->currentGroup(), group);
    QTRY_VERIFY(QApplication::activePopupWidget());
    QApplication::activePopupWidget()->close();
    QTRY_VERIFY(!QApplication::activePopupWidget());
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
    QPointer<ModernUI::QuickThemeEditorDialog> dialog = ModernUI::QuickThemeEditorDialog::open(m_mainWindow.data());
    QVERIFY(dialog);
    QTRY_VERIFY(dialog->isReady());
    auto editor = dialog->editor();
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
    dialog->close();
    QTRY_VERIFY(!dialog);
}

void TestGuiModernQuick::testThemeEditorDialog()
{
    QPointer<ModernUI::QuickThemeEditorDialog> dialog = ModernUI::QuickThemeEditorDialog::open(m_mainWindow.data());
    QVERIFY(dialog);
    QTRY_VERIFY(dialog->isReady());
    QCOMPARE(dialog->rootItem()->objectName(), QStringLiteral("modernQuickThemeEditorRoot"));
    QVERIFY(dialog->quickWidget()->errors().isEmpty());
    QCOMPARE(dialog->quickWidget()->engine(), ModernUI::QuickDatabaseView::sharedEngine());
    QVERIFY(findItem(dialog->rootItem(), "modernThemePreview"));
    // Opening again raises the same dialog
    QCOMPARE(ModernUI::QuickThemeEditorDialog::open(m_mainWindow.data()), dialog.data());

    auto editor = dialog->editor();
    const auto presets = editor->accentPresets();
    QVERIFY(presets.size() > 1);
    const auto accent = presets.last().toMap().value("id").toString();
    editor->setAccent(accent);
    QCOMPARE(Appearance::current().accent, accent);
    QCOMPARE(editor->accent(), accent);

    editor->setCustomAccent(QColor("#8844cc"));
    QVERIFY(Appearance::current().hasCustomAccent());
    QVERIFY(editor->customAccent());

    editor->setDensity(QStringLiteral("compact"));
    QCOMPARE(Appearance::current().density, ModernUI::Density::Compact);
    editor->setCorners(QStringLiteral("square"));
    QCOMPARE(Appearance::current().corners, ModernUI::Corners::Square);
    editor->setSecondaryLine(false);
    QVERIFY(!Appearance::current().showSecondaryLine);

    editor->setAreaColor(QStringLiteral("sidebar"), QColor("#f3eee4"));
    const bool dark = editor->editingDark();
    QCOMPARE(Appearance::current().panelColor(ColorRole::Sidebar, dark), QColor("#f3eee4"));
    editor->resetArea(QStringLiteral("sidebar"));
    QVERIFY(!Appearance::current().panelColor(ColorRole::Sidebar, dark).isValid());

    // The Qt Quick views follow immediately
    QTRY_COMPARE(ModernUI::QuickDatabaseView::sharedTheme()->property("entryRowHeight").toInt(),
                 Appearance::current().entryRowHeight());
    QVERIFY(!ModernUI::QuickDatabaseView::sharedTheme()->property("showSecondaryLine").toBool());

    // Reset keeps the custom style sheet
    auto withSheet = Appearance::current();
    withSheet.customStyleSheet = QStringLiteral("QWidget {}");
    withSheet.save();
    editor->resetToDefaults();
    QCOMPARE(Appearance::current().density, Appearance::defaults().density);
    QCOMPARE(Appearance::current().customStyleSheet, QStringLiteral("QWidget {}"));

    // Previewing dark mode is undone when the editor closes
    const auto before = config()->get(Config::GUI_ApplicationTheme).toString();
    editor->setEditingDark(!dark);
    QCOMPARE(editor->editingDark(), !dark);
    QVERIFY(QMetaObject::invokeMethod(findItem(dialog->rootItem(), "modernThemeDone"), "clicked"));
    QTRY_VERIFY(!dialog);
    QCOMPARE(config()->get(Config::GUI_ApplicationTheme).toString(), before);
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

        emit clipboard() -> updateCountdown(70, QStringLiteral("Clearing the clipboard in 7 seconds…"));
        QTest::qWait(500);
        QVERIFY(m_mainWindow->grab().save(QDir(dir).absoluteFilePath(QStringLiteral("quick-toast-%1.png").arg(theme))));
        emit clipboard() -> updateCountdown(-1, QString());
        QTest::qWait(2200);

        openEditor(QStringLiteral("Git Hosting"));
        QTest::qWait(400);
        QVERIFY(
            m_mainWindow->grab().save(QDir(dir).absoluteFilePath(QStringLiteral("quick-editor-%1.png").arg(theme))));
        QMetaObject::invokeMethod(item("modernQuickEditorCancel"), "clicked");
        QTRY_VERIFY(!bridge()->editor());

        QPointer<ModernUI::QuickThemeEditorDialog> dialog = ModernUI::QuickThemeEditorDialog::open(m_mainWindow.data());
        QTRY_VERIFY(dialog && dialog->isReady());
        dialog->editor()->generate(QColor("#3d7bd9"), 0.5);
        QTest::qWait(400);
        QVERIFY(
            dialog->grab().save(QDir(dir).absoluteFilePath(QStringLiteral("quick-theme-editor-%1.png").arg(theme))));
        dialog->editor()->resetToDefaults();
        dialog->close();
        QTRY_VERIFY(!dialog);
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
