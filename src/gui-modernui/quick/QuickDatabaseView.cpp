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

#include <QDebug>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickWidget>
#include <QVBoxLayout>

#include "QuickBridge.h"
#include "QuickImageProvider.h"
#include "QuickTheme.h"
#include "SecretText.h"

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
            qRegisterMetaType<QuickPalette>();
        }
    } // namespace

    QuickDatabaseView::QuickDatabaseView(DatabaseWidget* dbWidget,
                                         GroupView* groupView,
                                         TagView* tagView,
                                         EntryView* entryView,
                                         QWidget* parent)
        : QWidget(parent)
        , m_quick(new QQuickWidget(this))
        , m_bridge(new QuickBridge(dbWidget, groupView, tagView, entryView, this))
        , m_theme(new QuickTheme(this))
    {
        setObjectName(QStringLiteral("modernQuickView"));
        registerTypes();

        auto layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->addWidget(m_quick);

        m_quick->setObjectName(QStringLiteral("modernQuickWidget"));
        m_quick->setResizeMode(QQuickWidget::SizeRootObjectToView);
        m_quick->setFocusPolicy(Qt::StrongFocus);
        m_quick->setClearColor(m_theme->main().background);

        auto engine = m_quick->engine();
        // Offline only: QML and images come from the application resources; no network access manager use.
        engine->addImageProvider(QStringLiteral("modern"), new QuickImageProvider(dbWidget));
        engine->rootContext()->setContextProperty(QStringLiteral("kpxc"), m_bridge);
        engine->rootContext()->setContextProperty(QStringLiteral("theme"), m_theme);

        m_quick->setSource(QUrl(QStringLiteral("qrc:/modernquick/DatabaseView.qml")));
        if (m_quick->status() == QQuickWidget::Ready && m_quick->rootObject()) {
            m_ready = true;
        } else {
            // QML diagnostics contain file/line information only (no database content)
            for (const auto& error : m_quick->errors()) {
                qWarning() << "Modern UI Qt Quick:" << error.toString();
            }
        }
    }

    bool QuickDatabaseView::isReady() const
    {
        return m_ready;
    }

    void QuickDatabaseView::applyTheme()
    {
        m_theme->refresh();
        m_quick->setClearColor(m_theme->main().background);
    }

    QQuickWidget* QuickDatabaseView::quickWidget() const
    {
        return m_quick;
    }

    QuickBridge* QuickDatabaseView::bridge() const
    {
        return m_bridge;
    }
} // namespace ModernUI
