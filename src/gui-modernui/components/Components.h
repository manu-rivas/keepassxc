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

#ifndef KEEPASSXC_MODERNUI_COMPONENTS_H
#define KEEPASSXC_MODERNUI_COMPONENTS_H

#include <QPixmap>
#include <QWidget>

#include <functional>

#include "gui-modernui/theme/Theme.h"

class QFrame;
class QLabel;
class QPushButton;
class QToolButton;

/**
 * Reusable Modern UI building blocks. Visual styling comes from the
 * `modernRole` dynamic property matched by resources/modern.qss.
 */
class Entry;
class QPainter;

namespace ModernUI
{
    void setRole(QWidget* widget, const QString& role);

    QIcon themedIcon(const QString& name, const QColor& color);

    /**
     * Entry avatar: a soft tinted tile with the title's initial for entries using a built-in icon,
     * or the entry's own custom icon on a neutral tile. Expired entries get a small badge.
     * Uses only title and icon metadata (never secret fields).
     */
    void paintEntryAvatar(QPainter* painter,
                          const QRect& rect,
                          const Entry* entry,
                          const QString& title,
                          const Theme& theme);
    QPixmap
    entryAvatarPixmap(const Entry* entry, const QString& title, int size, const Theme& theme, qreal devicePixelRatio);

    /**
     * Gives every KMessageWidget under root (and root itself) the Modern look: a slim tinted card with
     * an accent edge instead of the saturated gradient bar. KMessageWidget re-applies its own style sheet on
     * every message; an event filter restores the Modern one. Text, actions and behavior are unchanged.
     */
    void styleMessageWidgets(QWidget* root);

    QLabel* createLabel(const QString& text, const QString& role, TextStyle style, QWidget* parent = nullptr);

    /// "text (shortcut)" using the current shortcut of an existing MainWindow action, or just text.
    QString shortcutToolTip(const QString& text, const QString& actionObjectName);

    // Flat icon-only button. `accessibleName` doubles as the tooltip.
    QToolButton* createIconButton(const QString& iconName, const QString& accessibleName, QWidget* parent = nullptr);

    // role: "primary" or "secondary"
    QPushButton* createButton(const QString& text, const QString& role, QWidget* parent = nullptr);

    // Sidebar navigation row (icon + label)
    QPushButton* createNavButton(const QString& iconName, const QString& text, QWidget* parent = nullptr);

    QFrame* createDivider(QWidget* parent = nullptr);

    /**
     * Modern look for an upstream PasswordGeneratorWidget (style sheet and layout margins only; options and
     * generation are unchanged). `card` frames it as a card, for the main window page.
     */
    void stylePasswordGenerator(QWidget* generator, const Theme& theme, bool card);

    /**
     * Styles the generator popup that `passwordWidget` (an upstream PasswordWidget) opens, when it opens.
     */
    void styleGeneratorPopups(QWidget* passwordWidget);

    // Re-tint icons of every Modern button below `root` after an appearance change.
    void refreshIcons(QWidget* root, const Theme& theme);

    /**
     * Centered icon + title + message placeholder for empty lists and panels.
     */
    class EmptyState : public QWidget
    {
        Q_OBJECT

    public:
        explicit EmptyState(QWidget* parent = nullptr);

        void setContent(const QString& iconName, const QString& title, const QString& message);
        // Optional call to action below the message; an empty text hides it.
        void setAction(const QString& text, std::function<void()> callback, bool enabled = true);
        QPushButton* actionButton() const;
        void applyTheme(const Theme& theme);

    private:
        QLabel* m_icon;
        QLabel* m_title;
        QLabel* m_message;
        QPushButton* m_action;
        std::function<void()> m_callback;
        QString m_iconName;
        Theme m_theme;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_COMPONENTS_H
