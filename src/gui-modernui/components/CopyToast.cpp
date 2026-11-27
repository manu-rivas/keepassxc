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

#include "CopyToast.h"

#include <QBoxLayout>
#include <QEvent>
#include <QGraphicsOpacityEffect>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QVariantAnimation>

#include "gui-modernui/components/Components.h"
#include "gui-modernui/theme/Theme.h"
#include "gui/Clipboard.h"

namespace ModernUI
{
    namespace
    {
        constexpr int Radius = 12;
        constexpr int BottomMargin = 20;
        constexpr int ProgressHeight = 3;
        constexpr int SlideDistance = 10;
        constexpr int ClearedNoticeMs = 1600;
    } // namespace

    CopyToast::CopyToast(QWidget* host)
        : QWidget(host)
        , m_icon(new QLabel(this))
        , m_title(new QLabel(this))
        , m_message(new QLabel(this))
        , m_clear(new QPushButton(tr("Clear now"), this))
        , m_opacity(new QGraphicsOpacityEffect(this))
        , m_showAnimation(new QVariantAnimation(this))
        , m_progressAnimation(new QVariantAnimation(this))
    {
        Q_ASSERT(host);
        setObjectName(QStringLiteral("modernCopyToast"));
        setAccessibleName(tr("Clipboard notice"));
        setAttribute(Qt::WA_TranslucentBackground);

        m_title->setFont(Theme::font(TextStyle::BodyStrong));
        m_message->setFont(Theme::font(TextStyle::Caption));
        m_clear->setFont(Theme::font(TextStyle::BodyStrong));
        m_clear->setCursor(Qt::PointingHandCursor);
        m_clear->setFocusPolicy(Qt::TabFocus);
        m_clear->setFlat(true);
        connect(m_clear, &QPushButton::clicked, clipboard(), &Clipboard::clearCopiedText);

        auto texts = new QVBoxLayout();
        texts->setSpacing(1);
        texts->addWidget(m_title);
        texts->addWidget(m_message);

        auto layout = new QHBoxLayout(this);
        layout->setContentsMargins(Metrics::SpaceLg, Metrics::SpaceMd, Metrics::SpaceMd, Metrics::SpaceMd + 1);
        layout->setSpacing(Metrics::SpaceMd);
        layout->addWidget(m_icon, 0, Qt::AlignVCenter);
        layout->addLayout(texts, 1);
        layout->addSpacing(Metrics::SpaceSm);
        layout->addWidget(m_clear, 0, Qt::AlignVCenter);

        // Fade and slide in/out
        m_opacity->setOpacity(0.0);
        setGraphicsEffect(m_opacity);
        m_showAnimation->setDuration(180);
        m_showAnimation->setEasingCurve(QEasingCurve::OutCubic);
        connect(m_showAnimation, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
            m_shown = value.toReal();
            m_opacity->setOpacity(m_shown);
            reposition();
        });
        connect(m_showAnimation, &QVariantAnimation::finished, this, [this] {
            if (!m_showing) {
                hide();
            }
        });

        // Smooth progress between the once-per-second countdown updates
        m_progressAnimation->setDuration(300);
        m_progressAnimation->setEasingCurve(QEasingCurve::OutQuad);
        connect(m_progressAnimation, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
            m_progress = value.toReal();
            update();
        });

        m_hideTimer.setSingleShot(true);
        connect(&m_hideTimer, &QTimer::timeout, this, [this] { animateVisible(false); });

        host->installEventFilter(this);
        hide();
        applyTheme(Theme::current());
    }

    void CopyToast::applyTheme(const Theme& theme)
    {
        // Inverted surface: stands out on every panel color and keeps the text contrast of the theme
        const auto& colors = theme.colors();
        m_background = colors.textPrimary;
        m_foreground = colors.content;
        // 80 % content over the inverted surface: softer, still well above 4.5:1
        m_foregroundSecondary = QColor::fromRgbF(colors.content.redF() * 0.8 + colors.textPrimary.redF() * 0.2,
                                                 colors.content.greenF() * 0.8 + colors.textPrimary.greenF() * 0.2,
                                                 colors.content.blueF() * 0.8 + colors.textPrimary.blueF() * 0.2);
        m_icon->setPixmap(themedIcon(QStringLiteral("check"), m_foreground).pixmap(Metrics::IconMd, Metrics::IconMd));
        setStyleSheet(QStringLiteral("QLabel { background: transparent; color: %1; }"
                                     "QLabel#modernCopyToastMessage { color: %2; }"
                                     "QPushButton { background: transparent; border: none; color: %1;"
                                     " padding: 4px 8px; border-radius: 6px; }"
                                     "QPushButton:hover { background: %3; }"
                                     "QPushButton:focus { border: 1px solid %1; }")
                          .arg(m_foreground.name(), m_foregroundSecondary.name(), [this] {
                              QColor hover = m_foreground;
                              hover.setAlphaF(0.14);
                              return hover.name(QColor::HexArgb);
                          }()));
        m_message->setObjectName(QStringLiteral("modernCopyToastMessage"));
        update();
    }

    qreal CopyToast::progress() const
    {
        return m_progress;
    }

    QString CopyToast::title() const
    {
        return m_title->text();
    }

    QString CopyToast::message() const
    {
        return m_message->isHidden() ? QString() : m_message->text();
    }

    QPushButton* CopyToast::clearButton() const
    {
        return m_clear;
    }

    bool CopyToast::isShowing() const
    {
        return m_showing;
    }

    void CopyToast::showCountdown(int percentage, const QString& message)
    {
        if (percentage < 0) {
            // Cleared (timeout or "Clear now"): confirm briefly, then fade out
            if (!m_showing) {
                return;
            }
            m_title->setText(tr("Clipboard cleared"));
            m_message->hide();
            m_clear->hide();
            m_progressAnimation->stop();
            m_progress = 0.0;
            adjustSize();
            reposition();
            update();
            m_hideTimer.start(ClearedNoticeMs);
            return;
        }

        m_hideTimer.stop();
        m_title->setText(tr("Copied to clipboard"));
        m_message->setText(message);
        m_message->setVisible(!message.isEmpty());
        m_clear->show();

        const qreal target = qBound(0, percentage, 100) / 100.0;
        m_progressAnimation->stop();
        if (!m_showing) {
            m_progress = target; // a fresh copy starts full, without animating up
        } else {
            m_progressAnimation->setStartValue(m_progress);
            m_progressAnimation->setEndValue(target);
            m_progressAnimation->start();
        }
        adjustSize();
        animateVisible(true);
        update();
    }

    void CopyToast::animateVisible(bool visible)
    {
        if (visible == m_showing && (visible ? isVisible() : true)) {
            reposition();
            return;
        }
        m_showing = visible;
        if (visible) {
            show();
            raise();
        }
        m_showAnimation->stop();
        m_showAnimation->setStartValue(m_shown);
        m_showAnimation->setEndValue(visible ? 1.0 : 0.0);
        m_showAnimation->start();
    }

    void CopyToast::reposition()
    {
        auto host = parentWidget();
        if (!host) {
            return;
        }
        const int maxWidth = qMax(200, host->width() - 2 * Metrics::SpaceLg);
        const auto hint = sizeHint();
        const int width = qMin(qMax(hint.width(), 320), maxWidth);
        resize(width, hint.height());
        const int slide = qRound((1.0 - m_shown) * SlideDistance);
        move((host->width() - width) / 2, host->height() - height() - BottomMargin + slide);
    }

    bool CopyToast::eventFilter(QObject* watched, QEvent* event)
    {
        if (watched == parentWidget() && event->type() == QEvent::Resize && isVisible()) {
            reposition();
        }
        return QWidget::eventFilter(watched, event);
    }

    void CopyToast::paintEvent(QPaintEvent* event)
    {
        Q_UNUSED(event)
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const QRectF bounds = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        QPainterPath shape;
        shape.addRoundedRect(bounds, Radius, Radius);
        painter.fillPath(shape, m_background);

        // Countdown: a thin bar along the bottom edge that drains as the clear time approaches
        if (m_progress > 0.0) {
            painter.save();
            painter.setClipPath(shape);
            QColor track = m_foreground;
            track.setAlphaF(0.12);
            const QRectF bar(bounds.left(), bounds.bottom() - ProgressHeight, bounds.width(), ProgressHeight);
            painter.fillRect(bar, track);
            QColor fill = m_foreground;
            fill.setAlphaF(0.55);
            painter.fillRect(QRectF(bar.left(), bar.top(), bar.width() * m_progress, bar.height()), fill);
            painter.restore();
        }
    }
} // namespace ModernUI
