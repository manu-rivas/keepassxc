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

#include "QuickDatabaseView.h"

#include <QCoreApplication>
#include <QDebug>
#include <QEvent>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QQmlAbstractUrlInterceptor>
#include <QQmlNetworkAccessManagerFactory>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWidget>
#include <QQuickWindow>
#include <QVBoxLayout>

#include "QuickBridge.h"
#include "QuickEntryEditor.h"
#include "QuickGroupEditor.h"
#include "QuickIconLibrary.h"
#include "QuickImageProvider.h"
#include "QuickInputGuard.h"
#include "QuickPasswordGenerator.h"
#include "QuickTheme.h"
#include "SecretText.h"
#include "gui/DatabaseWidget.h"

// Q_INIT_RESOURCE must be used from the global namespace; resources in static libraries are not
// registered automatically.
static void initModernQuickResources()
{
    Q_INIT_RESOURCE(modernquick);
}

namespace ModernUI
{
    namespace
    {
        QPointer<QQmlEngine> s_engine;
        QPointer<QuickTheme> s_theme;
        QAtomicInt s_blockedRequests;

        // The Qt Quick scene never reaches the network. Database content is shown as plain text, so nothing
        // should ask for a remote resource; if something ever does (a rich text <img>, an Image source), the
        // request is answered here with an error instead of leaving the process.
        class BlockedReply : public QNetworkReply
        {
        public:
            BlockedReply(QNetworkAccessManager::Operation operation, const QNetworkRequest& request, QObject* parent)
                : QNetworkReply(parent)
            {
                setOperation(operation);
                setRequest(request);
                setUrl(request.url());
                setError(QNetworkReply::ConnectionRefusedError, QStringLiteral("Network access is disabled"));
                setFinished(true);
                QMetaObject::invokeMethod(
                    this,
                    [this] {
                        emit errorOccurred(QNetworkReply::ConnectionRefusedError);
                        emit finished();
                    },
                    Qt::QueuedConnection);
            }

            void abort() override
            {
            }

            qint64 bytesAvailable() const override
            {
                return 0;
            }

        protected:
            qint64 readData(char*, qint64) override
            {
                return -1;
            }
        };

        class BlockedNetworkAccessManager : public QNetworkAccessManager
        {
        public:
            using QNetworkAccessManager::QNetworkAccessManager;

        protected:
            QNetworkReply* createRequest(Operation operation, const QNetworkRequest& request, QIODevice*) override
            {
                s_blockedRequests.ref();
                return new BlockedReply(operation, request, this);
            }
        };

        class BlockedNetworkFactory : public QQmlNetworkAccessManagerFactory
        {
        public:
            QNetworkAccessManager* create(QObject* parent) override
            {
                return new BlockedNetworkAccessManager(parent);
            }
        };

        // Resources named by the scene (image sources, fonts...) only come from the compiled-in resources and
        // the in-process image provider. QML modules and their files keep loading from Qt's own import paths.
        class LocalUrlInterceptor : public QQmlAbstractUrlInterceptor
        {
        public:
            QUrl intercept(const QUrl& url, DataType type) override
            {
                if (type != UrlString || url.isEmpty() || url.isRelative()) {
                    return url;
                }
                const auto scheme = url.scheme();
                if (scheme == QLatin1String("qrc") || scheme == QLatin1String("image")) {
                    return url;
                }
                s_blockedRequests.ref();
                return {};
            }
        };

        BlockedNetworkFactory s_networkFactory;
        LocalUrlInterceptor s_urlInterceptor;

        void registerTypes()
        {
            static bool registered = false;
            if (registered) {
                return;
            }
            registered = true;
            initModernQuickResources();
            qmlRegisterType<SecretText>("org.keepassxc.modern", 1, 0, "SecretText");
            qmlRegisterUncreatableType<QuickBridge>(
                "org.keepassxc.modern", 1, 0, "Bridge", QStringLiteral("Provided by KeePassXC"));
            qmlRegisterUncreatableType<QuickEntryEditor>(
                "org.keepassxc.modern", 1, 0, "EditorSession", QStringLiteral("Provided by KeePassXC"));
            qmlRegisterUncreatableType<QuickGroupEditor>(
                "org.keepassxc.modern", 1, 0, "GroupEditorSession", QStringLiteral("Provided by KeePassXC"));
            qmlRegisterUncreatableType<QuickIconLibrary>(
                "org.keepassxc.modern", 1, 0, "IconLibrary", QStringLiteral("Provided by KeePassXC"));
            qmlRegisterUncreatableType<QuickPasswordGenerator>(
                "org.keepassxc.modern", 1, 0, "PasswordGeneratorSession", QStringLiteral("Provided by KeePassXC"));
            qmlRegisterUncreatableType<QuickReports>(
                "org.keepassxc.modern", 1, 0, "ReportsSession", QStringLiteral("Provided by KeePassXC"));
            qmlRegisterUncreatableType<QuickDatabaseSettings>(
                "org.keepassxc.modern", 1, 0, "DatabaseSettingsSession", QStringLiteral("Provided by KeePassXC"));
            qmlRegisterUncreatableType<QuickDatabaseSecurity>(
                "org.keepassxc.modern", 1, 0, "DatabaseSecuritySession", QStringLiteral("Provided by KeePassXC"));
            qmlRegisterUncreatableType<QuickThemeEditor>(
                "org.keepassxc.modern", 1, 0, "AppearanceSession", QStringLiteral("Provided by KeePassXC"));
            qmlRegisterUncreatableType<QuickSettings>(
                "org.keepassxc.modern", 1, 0, "SettingsSession", QStringLiteral("Provided by KeePassXC"));
            qRegisterMetaType<QuickPalette>();
        }
    } // namespace

    QQmlEngine* QuickDatabaseView::sharedEngine()
    {
        if (!s_engine) {
            registerTypes();
            // Lives as long as the application; offline only (QML and images come from resources and the
            // in-process image provider).
            s_engine = new QQmlEngine(QCoreApplication::instance());
            s_engine->setNetworkAccessManagerFactory(&s_networkFactory);
            s_engine->addUrlInterceptor(&s_urlInterceptor);
            s_engine->addImageProvider(QStringLiteral("modern"), new QuickImageProvider());
            s_theme = new QuickTheme(s_engine);
            s_engine->rootContext()->setContextProperty(QStringLiteral("theme"), s_theme);
            s_engine->rootContext()->setContextProperty(QStringLiteral("inputGuard"), new QuickInputGuard(s_engine));
        }
        return s_engine;
    }

    QuickTheme* QuickDatabaseView::sharedTheme()
    {
        sharedEngine();
        return s_theme;
    }

    namespace
    {
        int s_engineUsers = 0;
    } // namespace

    void QuickDatabaseView::acquireEngine()
    {
        sharedEngine();
        ++s_engineUsers;
    }

    void QuickDatabaseView::releaseEngine()
    {
        if (--s_engineUsers > 0) {
            return;
        }
        s_engineUsers = 0;
        auto engine = s_engine;
        s_engine = nullptr;
        s_theme = nullptr;
        delete engine; // also deletes the theme object and the image provider
    }

    int QuickDatabaseView::blockedRequests()
    {
        return s_blockedRequests.loadRelaxed();
    }

    void QuickDatabaseView::releaseMemory()
    {
        // After a lock: drop what the scene no longer shows (JavaScript strings of the closed database,
        // unused components) instead of waiting for the next collection.
        if (s_engine) {
            s_engine->collectGarbage();
            s_engine->trimComponentCache();
        }
    }

    void QuickDatabaseView::refreshTheme()
    {
        if (s_theme) {
            s_theme->refresh();
        }
    }

    QuickDatabaseView::QuickDatabaseView(DatabaseWidget* dbWidget,
                                         GroupView* groupView,
                                         TagView* tagView,
                                         EntryView* entryView,
                                         QWidget* parent)
        : QWidget(parent)
        , m_quick(new QQuickWidget(sharedEngine(), this))
        , m_bridge(nullptr)
        , m_context(new QQmlContext(sharedEngine()->rootContext(), this))
        , m_imageKey(QuickImageProvider::registerDatabase(dbWidget))
    {
        setObjectName(QStringLiteral("modernQuickView"));
        acquireEngine();
        m_bridge = new QuickBridge(dbWidget, groupView, tagView, entryView, m_imageKey, this);
        // Queued: the scene has dropped its bindings to the locked database by then
        connect(
            dbWidget,
            &DatabaseWidget::databaseLocked,
            this,
            [this] {
                releaseMemory();
                if (m_quick && m_quick->quickWindow()) {
                    m_quick->quickWindow()->releaseResources();
                    // The widget keeps the last frame it drew, and it is hidden now, so nothing would
                    // redraw it: render the locked scene over a frame that may show a revealed secret
                    m_quick->grabFramebuffer();
                }
            },
            Qt::QueuedConnection);

        auto layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->addWidget(m_quick);

        m_quick->setObjectName(QStringLiteral("modernQuickWidget"));
        m_quick->setFocusPolicy(Qt::StrongFocus);
        m_quick->installEventFilter(this);
        updateClearColor();
        connect(sharedTheme(), &QuickTheme::changed, this, &QuickDatabaseView::updateClearColor);

        // Per-view context: the shared engine's root context provides "theme", this one adds "kpxc"
        m_context->setContextProperty(QStringLiteral("kpxc"), m_bridge);
        QQmlComponent component(sharedEngine(), QUrl(QStringLiteral("qrc:/modernquick/DatabaseView.qml")));
        QObject* object = component.isReady() ? component.create(m_context) : nullptr;
        m_root = qobject_cast<QQuickItem*>(object);
        if (m_root) {
            m_root->setParent(this);
            m_root->setParentItem(m_quick->quickWindow()->contentItem());
            m_root->setSize(m_quick->size());
            m_ready = true;
        } else {
            delete object;
            // QML diagnostics contain file/line information only (no database content)
            for (const auto& error : component.errors()) {
                qWarning() << "Modern UI Qt Quick:" << error.toString();
            }
        }
    }

    QuickDatabaseView::~QuickDatabaseView()
    {
        // The scene goes first: its bindings reference the bridge and the context
        delete m_root.data();
        delete m_quick;
        m_quick = nullptr;
        delete m_context;
        m_context = nullptr;
        QuickImageProvider::unregisterDatabase(m_imageKey);
        releaseEngine();
    }

    bool QuickDatabaseView::eventFilter(QObject* watched, QEvent* event)
    {
        if (watched == m_quick && event->type() == QEvent::Resize && m_root) {
            m_root->setSize(m_quick->size());
        }
        return QWidget::eventFilter(watched, event);
    }

    void QuickDatabaseView::updateClearColor()
    {
        m_quick->setClearColor(sharedTheme()->main().background);
    }

    bool QuickDatabaseView::isReady() const
    {
        return m_ready;
    }

    QQuickWidget* QuickDatabaseView::quickWidget() const
    {
        return m_quick;
    }

    QQuickItem* QuickDatabaseView::rootItem() const
    {
        return m_root;
    }

    QuickBridge* QuickDatabaseView::bridge() const
    {
        return m_bridge;
    }
} // namespace ModernUI
