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

#include "QuickPanel.h"

#include <QDebug>
#include <QEvent>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWidget>
#include <QVBoxLayout>

#include "QuickDatabaseView.h"
#include "QuickTheme.h"

namespace ModernUI
{
    QuickPanel::QuickPanel(const QString& qmlFile, const QHash<QString, QObject*>& contextObjects, QWidget* parent)
        : QWidget(parent)
        , m_quick(new QQuickWidget(QuickDatabaseView::sharedEngine(), this))
        , m_context(new QQmlContext(QuickDatabaseView::sharedEngine()->rootContext(), this))
    {
        QuickDatabaseView::acquireEngine();
        auto layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->addWidget(m_quick);
        m_quick->setFocusPolicy(Qt::StrongFocus);
        // Files dropped on the scene go to the main window, which opens databases (QQuickWidget would
        // otherwise take the drag and drop it on nothing)
        m_quick->setAcceptDrops(false);
        m_quick->installEventFilter(this);
        m_quick->setClearColor(QuickDatabaseView::sharedTheme()->main().background);
        connect(QuickDatabaseView::sharedTheme(), &QuickTheme::changed, this, [this] {
            if (m_quick) {
                m_quick->setClearColor(QuickDatabaseView::sharedTheme()->main().background);
            }
        });

        for (auto it = contextObjects.cbegin(); it != contextObjects.cend(); ++it) {
            m_context->setContextProperty(it.key(), it.value());
        }
        QQmlComponent component(QuickDatabaseView::sharedEngine(),
                                QUrl(QStringLiteral("qrc:/modernquick/%1").arg(qmlFile)));
        QObject* object = component.isReady() ? component.create(m_context) : nullptr;
        m_root = qobject_cast<QQuickItem*>(object);
        if (m_root) {
            m_root->setParent(this);
            m_root->setParentItem(m_quick->quickWindow()->contentItem());
            m_root->setSize(m_quick->size());
        } else {
            delete object;
            for (const auto& error : component.errors()) {
                qWarning() << "Modern UI Qt Quick:" << error.toString();
            }
        }
    }

    QuickPanel::~QuickPanel()
    {
        // Scene first, then the widget and the context, then the engine reference
        delete m_root.data();
        delete m_quick;
        m_quick = nullptr;
        delete m_context;
        QuickDatabaseView::releaseEngine();
    }

    QQuickItem* QuickPanel::rootItem() const
    {
        return m_root;
    }

    QQuickWidget* QuickPanel::quickWidget() const
    {
        return m_quick;
    }

    bool QuickPanel::eventFilter(QObject* watched, QEvent* event)
    {
        if (watched == m_quick && m_root
            && (event->type() == QEvent::Resize || event->type() == QEvent::Show
                || event->type() == QEvent::ParentChange)) {
            // The widget's offscreen window can be recreated (e.g. inside the macOS unified toolbar): re-attach
            auto content = m_quick->quickWindow()->contentItem();
            if (m_root->parentItem() != content) {
                m_root->setParentItem(content);
            }
            m_root->setSize(m_quick->size());
        }
        return QWidget::eventFilter(watched, event);
    }
} // namespace ModernUI
