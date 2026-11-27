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

#ifndef KEEPASSXC_MODERNUI_QUICKPANEL_H
#define KEEPASSXC_MODERNUI_QUICKPANEL_H

#include <QPointer>
#include <QVariantMap>
#include <QWidget>

class QQmlContext;
class QQuickItem;
class QQuickWidget;

namespace ModernUI
{
    /**
     * A QML scene outside the database view (top bar, dialogs), on the shared engine.
     *
     * The panel holds a reference on the shared engine for its lifetime and destroys its scene before
     * releasing it. QML files come from the Qt resources only (qrc:/modernquick/...). contextObjects become
     * context properties of the scene.
     */
    class QuickPanel : public QWidget
    {
        Q_OBJECT

    public:
        QuickPanel(const QString& qmlFile, const QHash<QString, QObject*>& contextObjects, QWidget* parent = nullptr);
        ~QuickPanel() override;

        QQuickItem* rootItem() const;
        QQuickWidget* quickWidget() const;

    protected:
        bool eventFilter(QObject* watched, QEvent* event) override;

    private:
        QQuickWidget* m_quick;
        QQmlContext* m_context;
        QPointer<QQuickItem> m_root;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_QUICKPANEL_H
