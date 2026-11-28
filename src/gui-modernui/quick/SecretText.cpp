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

#include "SecretText.h"

#include <QFontMetrics>
#include <QPainter>

#include "QuickBridge.h"
#include "core/Config.h"

namespace ModernUI
{
    namespace
    {
        const QChar Bullet(0x2022);

        // TOTP codes are shown in groups of three for readability ("123 456")
        QString formatTotp(const QString& code)
        {
            if (code.size() < 6) {
                return code;
            }
            QString grouped;
            for (int i = 0; i < code.size(); ++i) {
                if (i > 0 && i % 3 == 0) {
                    grouped += QLatin1Char(' ');
                }
                grouped += code[i];
            }
            return grouped;
        }

        // The "hide in the preview panel" settings are enforced here, not only by hiding a button in QML
        bool revealAllowed(SecretText::Kind kind)
        {
            return !config()
                        ->get(kind == SecretText::Totp ? Config::Security_HideTotpPreviewPanel
                                                       : Config::Security_HidePasswordPreviewPanel)
                        .toBool();
        }
    } // namespace

    SecretText::SecretText(QQuickItem* parent)
        : QQuickPaintedItem(parent)
    {
        setAntialiasing(true);
        // A TOTP code changes every period; repaint once per second while revealed
        m_totpTimer.setInterval(1000);
        connect(&m_totpTimer, &QTimer::timeout, this, [this] { update(); });
        updateImplicitSize();
    }

    QuickBridge* SecretText::bridge() const
    {
        return m_bridge;
    }

    void SecretText::setBridge(QuickBridge* bridge)
    {
        if (m_bridge == bridge) {
            return;
        }
        if (m_bridge) {
            disconnect(m_bridge, nullptr, this, nullptr);
        }
        m_bridge = bridge;
        if (m_bridge) {
            // A different entry is selected: hide the value again and repaint
            connect(m_bridge, &QuickBridge::currentChanged, this, [this] {
                if (m_kind == Password) {
                    setRevealed(false);
                }
                updateImplicitSize();
                update();
            });
        }
        updateImplicitSize();
        update();
        emit bridgeChanged();
    }

    SecretText::Kind SecretText::kind() const
    {
        return m_kind;
    }

    void SecretText::setKind(Kind kind)
    {
        if (m_kind == kind) {
            return;
        }
        m_kind = kind;
        updateTimer();
        updateImplicitSize();
        update();
        emit kindChanged();
    }

    bool SecretText::revealed() const
    {
        return m_revealed;
    }

    void SecretText::setRevealed(bool revealed)
    {
        if (revealed && !revealAllowed(m_kind)) {
            revealed = false;
        }
        if (m_revealed == revealed) {
            return;
        }
        m_revealed = revealed;
        updateTimer();
        updateImplicitSize();
        update();
        emit revealedChanged();
    }

    QColor SecretText::color() const
    {
        return m_color;
    }

    void SecretText::setColor(const QColor& color)
    {
        if (m_color == color) {
            return;
        }
        m_color = color;
        update();
        emit appearanceChanged();
    }

    QFont SecretText::font() const
    {
        return m_font;
    }

    void SecretText::setFont(const QFont& font)
    {
        if (m_font == font) {
            return;
        }
        m_font = font;
        updateImplicitSize();
        update();
        emit appearanceChanged();
    }

    void SecretText::updateTimer()
    {
        if (m_kind == Totp && m_revealed) {
            m_totpTimer.start();
        } else {
            m_totpTimer.stop();
        }
    }

    void SecretText::updateImplicitSize()
    {
        // Height only; the width is given by the layout so the value's length is not reported to QML
        const QFontMetrics metrics(m_font);
        setImplicitHeight(metrics.height());
        setImplicitWidth(metrics.horizontalAdvance(QString(MaskLength, Bullet)));
    }

    void SecretText::paint(QPainter* painter)
    {
        QString text;
        // The setting is checked again at paint time: it can change while a value is revealed
        if (m_revealed && m_bridge && revealAllowed(m_kind)) {
            text = m_bridge->secretValue(m_kind == Totp ? QuickBridge::Secret::Totp : QuickBridge::Secret::Password);
            if (m_kind == Totp) {
                text = formatTotp(text);
            }
        } else {
            text = QString(MaskLength, Bullet);
        }

        painter->setFont(m_font);
        painter->setPen(m_color);
        const QFontMetrics metrics(m_font);
        const QRectF area = boundingRect();
        painter->drawText(
            area, Qt::AlignLeft | Qt::AlignVCenter, metrics.elidedText(text, Qt::ElideRight, qRound(area.width())));
        // The local string is released here; nothing keeps the value after painting.
    }
} // namespace ModernUI
