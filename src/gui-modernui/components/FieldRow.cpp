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

#include "FieldRow.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QToolButton>
#include <QVBoxLayout>

#include "gui-modernui/components/Components.h"

namespace ModernUI
{
    namespace
    {
        const QString MaskText = QString(QChar(0x25CF)).repeated(8);
    }

    FieldRow::FieldRow(const QString& caption, QWidget* parent)
        : QWidget(parent)
        , m_caption(createLabel(caption, QStringLiteral("caption"), TextStyle::Caption, this))
        , m_value(createLabel({}, QStringLiteral("value"), TextStyle::Body, this))
        , m_actions(new QHBoxLayout())
    {
        auto layout = new QHBoxLayout(this);
        layout->setContentsMargins(Metrics::SpaceLg, Metrics::SpaceSm + 2, Metrics::SpaceSm, Metrics::SpaceSm + 2);
        layout->setSpacing(Metrics::SpaceSm);

        auto text = new QVBoxLayout();
        text->setSpacing(2);
        text->setContentsMargins(0, 0, 0, 0);
        text->addWidget(m_caption);
        text->addWidget(m_value);
        layout->addLayout(text, 1);

        m_actions->setSpacing(2);
        m_actions->setContentsMargins(0, 0, 0, 0);
        layout->addLayout(m_actions);

        m_value->setAccessibleName(caption);
        m_value->setTextInteractionFlags(Qt::TextSelectableByMouse);
        m_value->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        m_value->setMinimumWidth(40);
    }

    void FieldRow::setValueProvider(std::function<QString()> provider)
    {
        m_provider = std::move(provider);
        refresh();
    }

    void FieldRow::setSecret(bool secret, bool initiallyRevealed)
    {
        m_secret = secret;
        m_revealed = !secret || initiallyRevealed;

        if (secret && !m_revealButton) {
            m_revealButton =
                createIconButton(QStringLiteral("password-show-off"), tr("Show %1").arg(m_caption->text()));
            m_revealButton->setCheckable(true);
            connect(m_revealButton, &QToolButton::toggled, this, &FieldRow::setRevealed);
            m_actions->insertWidget(0, m_revealButton);
        }
        if (m_revealButton) {
            m_revealButton->setVisible(secret);
            QSignalBlocker blocker(m_revealButton);
            m_revealButton->setChecked(m_revealed);
        }
        setRevealed(m_revealed);
    }

    void FieldRow::setMultiline(bool multiline)
    {
        m_multiline = multiline;
        m_value->setWordWrap(multiline);
        m_value->setSizePolicy(QSizePolicy::Ignored, multiline ? QSizePolicy::Minimum : QSizePolicy::Preferred);
    }

    void FieldRow::setMonospace(bool monospace)
    {
        m_value->setFont(Theme::font(monospace ? TextStyle::Mono : TextStyle::Body));
    }

    void FieldRow::setValueRole(const QString& role)
    {
        setRole(m_value, role);
    }

    QToolButton*
    FieldRow::addAction(const QString& iconName, const QString& accessibleName, std::function<void()> callback)
    {
        auto button = createIconButton(iconName, accessibleName, this);
        connect(button, &QToolButton::clicked, this, [callback = std::move(callback)] { callback(); });
        m_actions->addWidget(button);
        return button;
    }

    void FieldRow::addTrailingWidget(QWidget* widget)
    {
        widget->setParent(this);
        m_actions->insertWidget(0, widget);
    }

    bool FieldRow::isRevealed() const
    {
        return m_revealed;
    }

    void FieldRow::setRevealed(bool revealed)
    {
        m_revealed = !m_secret || revealed;
        if (m_revealButton) {
            QSignalBlocker blocker(m_revealButton);
            m_revealButton->setChecked(m_revealed);
            const auto iconName = m_revealed ? QStringLiteral("password-show-on") : QStringLiteral("password-show-off");
            m_revealButton->setProperty("modernIconName", iconName);
            m_revealButton->setIcon(themedIcon(iconName, Theme::forPanel(ColorRole::Details).colors().textSecondary));
            const auto label = m_revealed ? tr("Hide %1") : tr("Show %1");
            m_revealButton->setToolTip(label.arg(m_caption->text()));
            m_revealButton->setAccessibleName(label.arg(m_caption->text()));
        }
        refresh();
    }

    void FieldRow::refresh()
    {
        if (m_secret && !m_revealed) {
            m_value->setText(MaskText);
            m_value->setAccessibleDescription(tr("Hidden"));
            m_value->setTextInteractionFlags(Qt::NoTextInteraction);
            return;
        }

        m_value->setAccessibleDescription({});
        // Revealed secrets are not selectable: copying goes through the clipboard action,
        // which applies clipboard expiration.
        m_value->setTextInteractionFlags(m_secret ? Qt::NoTextInteraction : Qt::TextSelectableByMouse);
        m_value->setText(m_provider ? m_provider() : QString());
    }
} // namespace ModernUI
