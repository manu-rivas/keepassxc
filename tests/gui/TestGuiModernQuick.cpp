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
#include <QMetaProperty>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWidget>
#include <QSplitter>
#include <QTest>

#include "config-keepassx-tests.h"
#include "core/Config.h"
#include "core/Entry.h"
#include "core/Group.h"
#include "crypto/Crypto.h"
#include "gui-modernui/InterfaceMode.h"
#include "gui-modernui/quick/QuickBridge.h"
#include "gui-modernui/quick/QuickDatabaseView.h"
#include "gui-modernui/quick/SecretText.h"
#include "gui-modernui/theme/Appearance.h"
#include "gui-modernui/theme/Theme.h"
#include "gui-modernui/views/DatabaseView.h"
#include "gui/Application.h"
#include "gui/Clipboard.h"
#include "gui/DatabaseTabWidget.h"
#include "gui/DatabaseWidget.h"
#include "gui/MainWindow.h"
#include "gui/entry/EntryView.h"
#include "gui/group/GroupModel.h"
#include "gui/group/GroupView.h"
#include "util/TemporaryFile.h"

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
    void testScreenshots();

private:
    ModernUI::QuickDatabaseView* quickView() const;
    QuickBridge* bridge() const;
    QQuickItem* item(const QString& objectName) const;
    int rowOf(const QString& title) const;
    void selectEntry(const QString& title);
    QStringList qmlStringValues() const;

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

QQuickItem* TestGuiModernQuick::item(const QString& objectName) const
{
    auto view = quickView();
    auto root = view ? view->quickWidget()->rootObject() : nullptr;
    if (!root) {
        return nullptr;
    }
    return root->objectName() == objectName ? root : root->findChild<QQuickItem*>(objectName);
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
QStringList TestGuiModernQuick::qmlStringValues() const
{
    QStringList values;
    auto collect = [&values](const QObject* object) {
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
    auto root = quickView()->quickWidget()->rootObject();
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
    QCOMPARE(view->quickWidget()->status(), QQuickWidget::Ready);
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
    QCOMPARE(bridge()->groupIcon(model->index(group)), QStringLiteral("group/%1").arg(group->uuidToHex()));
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
