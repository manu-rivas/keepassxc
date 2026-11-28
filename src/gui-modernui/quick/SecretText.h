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

#ifndef KEEPASSXC_MODERNUI_SECRETTEXT_H
#define KEEPASSXC_MODERNUI_SECRETTEXT_H

#include <QColor>
#include <QFont>
#include <QPointer>
#include <QQuickPaintedItem>
#include <QTimer>

namespace ModernUI
{
    class QuickBridge;

    /**
     * Displays a secret of the selected entry (password or TOTP code) without exposing it to QML.
     *
     * The value is read from QuickBridge::secretValue() inside paint() and only lives in a local string for
     * the duration of the paint call. It is never a property, a binding value, an accessible name or a
     * tooltip. While not revealed, a fixed number of bullets is drawn (the length is not disclosed).
     * Revealing is refused here when the "hide ... in the entry preview panel" setting of that secret is on.
     * QML type: Modern.SecretText (registered by QuickDatabaseView).
     */
    class SecretText : public QQuickPaintedItem
    {
        Q_OBJECT
        Q_PROPERTY(ModernUI::QuickBridge* bridge READ bridge WRITE setBridge NOTIFY bridgeChanged)
        Q_PROPERTY(Kind kind READ kind WRITE setKind NOTIFY kindChanged)
        Q_PROPERTY(bool revealed READ revealed WRITE setRevealed NOTIFY revealedChanged)
        Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY appearanceChanged)
        Q_PROPERTY(QFont font READ font WRITE setFont NOTIFY appearanceChanged)

    public:
        enum Kind
        {
            Password,
            Totp
        };
        Q_ENUM(Kind)

        static constexpr int MaskLength = 10;

        explicit SecretText(QQuickItem* parent = nullptr);

        QuickBridge* bridge() const;
        void setBridge(QuickBridge* bridge);
        Kind kind() const;
        void setKind(Kind kind);
        bool revealed() const;
        void setRevealed(bool revealed);
        QColor color() const;
        void setColor(const QColor& color);
        QFont font() const;
        void setFont(const QFont& font);

        void paint(QPainter* painter) override;

    signals:
        void bridgeChanged();
        void kindChanged();
        void revealedChanged();
        void appearanceChanged();

    private:
        void updateTimer();
        void updateImplicitSize();

        QPointer<QuickBridge> m_bridge;
        Kind m_kind = Password;
        bool m_revealed = false;
        QColor m_color;
        QFont m_font;
        QTimer m_totpTimer;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_SECRETTEXT_H
