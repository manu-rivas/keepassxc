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

#include "TotpRing.h"

#include <QPainter>

#include "core/Clock.h"

namespace ModernUI
{
    namespace
    {
        constexpr int RingSize = 16;
        constexpr qreal PenWidth = 2.0;
        constexpr int FrameIntervalMs = 100; // smooth enough for a 30 s period, cheap to paint
    } // namespace

    TotpRing::TotpRing(QWidget* parent)
        : QWidget(parent)
    {
        setObjectName(QStringLiteral("modernTotpRing"));
        setAccessibleName(tr("Time remaining for the one-time password"));
        setFixedSize(sizeHint());
        m_timer.setInterval(FrameIntervalMs);
        connect(&m_timer, &QTimer::timeout, this, qOverload<>(&QWidget::update));
    }

    void TotpRing::setPeriod(uint seconds)
    {
        m_period = qMax<uint>(1, seconds);
        update();
    }

    void TotpRing::setColors(const QColor& track, const QColor& normal, const QColor& warning)
    {
        m_track = track;
        m_normal = normal;
        m_warning = warning;
        update();
    }

    qint64 TotpRing::remainingMs() const
    {
        const qint64 periodMs = static_cast<qint64>(m_period) * 1000;
        return periodMs - (Clock::currentMilliSecondsSinceEpoch() % periodMs);
    }

    int TotpRing::remainingSeconds() const
    {
        return static_cast<int>((remainingMs() + 999) / 1000);
    }

    qreal TotpRing::remainingFraction() const
    {
        return static_cast<qreal>(remainingMs()) / (static_cast<qreal>(m_period) * 1000.0);
    }

    bool TotpRing::isWarning() const
    {
        return remainingSeconds() <= WarningSeconds;
    }

    QSize TotpRing::sizeHint() const
    {
        return {RingSize, RingSize};
    }

    void TotpRing::showEvent(QShowEvent* event)
    {
        QWidget::showEvent(event);
        m_timer.start();
    }

    void TotpRing::hideEvent(QHideEvent* event)
    {
        QWidget::hideEvent(event);
        m_timer.stop();
    }

    void TotpRing::paintEvent(QPaintEvent* event)
    {
        Q_UNUSED(event)
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const QRectF ring =
            QRectF(rect()).adjusted(PenWidth / 2 + 0.5, PenWidth / 2 + 0.5, -PenWidth / 2 - 0.5, -PenWidth / 2 - 0.5);

        QPen pen(m_track.isValid() ? m_track : palette().color(QPalette::Mid), PenWidth);
        painter.setPen(pen);
        painter.drawEllipse(ring);

        // Remaining time, drawn clockwise from 12 o'clock and draining as the period runs out
        const QColor normal = m_normal.isValid() ? m_normal : palette().color(QPalette::Highlight);
        const QColor warning = m_warning.isValid() ? m_warning : normal;
        pen.setColor(isWarning() ? warning : normal);
        pen.setCapStyle(Qt::RoundCap);
        painter.setPen(pen);
        const int span = qRound(-remainingFraction() * 360.0 * 16.0);
        painter.drawArc(ring, 90 * 16, span);
    }
} // namespace ModernUI
