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

#ifndef KEEPASSXC_MODERNUI_TOTPRING_H
#define KEEPASSXC_MODERNUI_TOTPRING_H

#include <QColor>
#include <QTimer>
#include <QWidget>

namespace ModernUI
{
    /**
     * Small countdown ring for the one-time password period. It only uses the clock and the TOTP step
     * (never the seed or the code), so it is shown even while the code itself is hidden.
     */
    class TotpRing : public QWidget
    {
        Q_OBJECT

    public:
        // Seconds at or below which the ring switches to the warning color.
        static constexpr int WarningSeconds = 5;

        explicit TotpRing(QWidget* parent = nullptr);

        void setPeriod(uint seconds);
        void setColors(const QColor& track, const QColor& normal, const QColor& warning);

        int remainingSeconds() const;
        qreal remainingFraction() const;
        bool isWarning() const;

        QSize sizeHint() const override;

    protected:
        void paintEvent(QPaintEvent* event) override;
        void showEvent(QShowEvent* event) override;
        void hideEvent(QHideEvent* event) override;

    private:
        qint64 remainingMs() const;

        QTimer m_timer;
        uint m_period = 30;
        QColor m_track;
        QColor m_normal;
        QColor m_warning;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_TOTPRING_H
