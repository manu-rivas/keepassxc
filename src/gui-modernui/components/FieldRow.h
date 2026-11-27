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

#ifndef KEEPASSXC_MODERNUI_FIELDROW_H
#define KEEPASSXC_MODERNUI_FIELDROW_H

#include <QWidget>

#include <functional>

class QHBoxLayout;
class QLabel;
class QToolButton;

namespace ModernUI
{
    /**
     * Caption + value row with trailing actions, used by the details panel.
     *
     * Security: the row never stores its value. The value is pulled from a
     * provider callback only when it has to be displayed. In secret mode it is
     * shown masked (fixed-length, so the length does not leak) until the user
     * explicitly reveals it, and re-masked on refresh. Secrets are never put in
     * tooltips or accessible names/descriptions.
     */
    class FieldRow : public QWidget
    {
        Q_OBJECT

    public:
        explicit FieldRow(const QString& caption, QWidget* parent = nullptr);

        void setValueProvider(std::function<QString()> provider);
        // Secret rows start masked unless initiallyRevealed is true and get a reveal toggle.
        void setSecret(bool secret, bool initiallyRevealed = false);
        void setMultiline(bool multiline);
        void setMonospace(bool monospace);
        void setValueRole(const QString& role);

        QToolButton* addAction(const QString& iconName, const QString& accessibleName, std::function<void()> callback);
        void addTrailingWidget(QWidget* widget);

        bool isRevealed() const;
        void setRevealed(bool revealed);
        // Re-read the value from the provider (only displayed if not masked).
        void refresh();

    private:
        std::function<QString()> m_provider;
        QLabel* m_caption;
        QLabel* m_value;
        QToolButton* m_revealButton = nullptr;
        QHBoxLayout* m_actions;
        bool m_secret = false;
        bool m_revealed = true;
        bool m_multiline = false;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_FIELDROW_H
