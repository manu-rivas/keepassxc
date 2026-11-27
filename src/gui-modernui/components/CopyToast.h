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

#ifndef KEEPASSXC_MODERNUI_COPYTOAST_H
#define KEEPASSXC_MODERNUI_COPYTOAST_H

#include <QColor>
#include <QTimer>
#include <QWidget>

class QGraphicsOpacityEffect;
class QLabel;
class QPushButton;
class QVariantAnimation;

namespace ModernUI
{
    class Theme;

    /**
     * Floating "Copied to clipboard" notice shown at the bottom of the Modern database view while the
     * clipboard clear countdown runs. It only displays the countdown that Clipboard already emits
     * (percentage and its non-secret status text); it never sees the copied value. "Clear now" calls the
     * existing Clipboard::clearCopiedText() slot.
     */
    class CopyToast : public QWidget
    {
        Q_OBJECT

    public:
        explicit CopyToast(QWidget* host);

        void applyTheme(const Theme& theme);

        // Progress bar value (0..1) and texts, for tests.
        qreal progress() const;
        QString title() const;
        QString message() const;
        QPushButton* clearButton() const;
        bool isShowing() const;

    public slots:
        // Connected to Clipboard::updateCountdown(); percentage < 0 means the clipboard was cleared.
        void showCountdown(int percentage, const QString& message);

    protected:
        void paintEvent(QPaintEvent* event) override;
        bool eventFilter(QObject* watched, QEvent* event) override;

    private:
        void animateVisible(bool visible);
        void reposition();

        QLabel* m_icon;
        QLabel* m_title;
        QLabel* m_message;
        QPushButton* m_clear;
        QGraphicsOpacityEffect* m_opacity;
        QVariantAnimation* m_showAnimation;
        QVariantAnimation* m_progressAnimation;
        QTimer m_hideTimer;
        qreal m_progress = 0.0;
        qreal m_shown = 0.0;
        bool m_showing = false;
        QColor m_background;
        QColor m_foreground;
        QColor m_foregroundSecondary;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_COPYTOAST_H
