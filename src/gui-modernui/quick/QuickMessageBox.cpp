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

#include "QuickMessageBox.h"

#include <QCloseEvent>
#include <QKeyEvent>
#include <QVBoxLayout>

#include "QuickPanel.h"

namespace ModernUI
{
    namespace
    {
        bool s_useStandard = false;
        constexpr int DialogWidth = 440;

        struct ButtonDef
        {
            MessageBox::Button button;
            const char* text;
            bool destructive;
        };

        // Display order: the ones that back out first, the ones that go ahead last
        const ButtonDef Defs[] = {
            {MessageBox::Help, QT_TRANSLATE_NOOP("ModernUI::QuickMessageDialog", "Help"), false},
            {MessageBox::Cancel, QT_TRANSLATE_NOOP("ModernUI::QuickMessageDialog", "Cancel"), false},
            {MessageBox::Close, QT_TRANSLATE_NOOP("ModernUI::QuickMessageDialog", "Close"), false},
            {MessageBox::Abort, QT_TRANSLATE_NOOP("ModernUI::QuickMessageDialog", "Abort"), false},
            {MessageBox::No, QT_TRANSLATE_NOOP("ModernUI::QuickMessageDialog", "No"), false},
            {MessageBox::NoToAll, QT_TRANSLATE_NOOP("ModernUI::QuickMessageDialog", "No to All"), false},
            {MessageBox::Skip, QT_TRANSLATE_NOOP("ModernUI::QuickMessageDialog", "Skip"), false},
            {MessageBox::Ignore, QT_TRANSLATE_NOOP("ModernUI::QuickMessageDialog", "Ignore"), false},
            {MessageBox::Discard, QT_TRANSLATE_NOOP("ModernUI::QuickMessageDialog", "Don't Save"), true},
            {MessageBox::Reset, QT_TRANSLATE_NOOP("ModernUI::QuickMessageDialog", "Reset"), false},
            {MessageBox::RestoreDefaults, QT_TRANSLATE_NOOP("ModernUI::QuickMessageDialog", "Restore Defaults"), false},
            {MessageBox::Retry, QT_TRANSLATE_NOOP("ModernUI::QuickMessageDialog", "Retry"), false},
            {MessageBox::Disable, QT_TRANSLATE_NOOP("ModernUI::QuickMessageDialog", "Disable"), false},
            {MessageBox::Merge, QT_TRANSLATE_NOOP("ModernUI::QuickMessageDialog", "Merge"), false},
            {MessageBox::Move, QT_TRANSLATE_NOOP("ModernUI::QuickMessageDialog", "Move"), false},
            {MessageBox::Empty, QT_TRANSLATE_NOOP("ModernUI::QuickMessageDialog", "Empty"), true},
            {MessageBox::Remove, QT_TRANSLATE_NOOP("ModernUI::QuickMessageDialog", "Remove"), true},
            {MessageBox::Delete, QT_TRANSLATE_NOOP("ModernUI::QuickMessageDialog", "Delete"), true},
            {MessageBox::Overwrite, QT_TRANSLATE_NOOP("ModernUI::QuickMessageDialog", "Overwrite"), true},
            {MessageBox::ContinueWithWeakPass,
             QT_TRANSLATE_NOOP("ModernUI::QuickMessageDialog", "Continue with weak password"),
             true},
            {MessageBox::Continue, QT_TRANSLATE_NOOP("ModernUI::QuickMessageDialog", "Continue"), false},
            {MessageBox::Apply, QT_TRANSLATE_NOOP("ModernUI::QuickMessageDialog", "Apply"), false},
            {MessageBox::Open, QT_TRANSLATE_NOOP("ModernUI::QuickMessageDialog", "Open"), false},
            {MessageBox::YesToAll, QT_TRANSLATE_NOOP("ModernUI::QuickMessageDialog", "Yes to All"), false},
            {MessageBox::Yes, QT_TRANSLATE_NOOP("ModernUI::QuickMessageDialog", "Yes"), false},
            {MessageBox::SaveAll, QT_TRANSLATE_NOOP("ModernUI::QuickMessageDialog", "Save All"), false},
            {MessageBox::Save, QT_TRANSLATE_NOOP("ModernUI::QuickMessageDialog", "Save"), false},
            {MessageBox::Ok, QT_TRANSLATE_NOOP("ModernUI::QuickMessageDialog", "OK"), false},
        };

        // Some texts are shared with the standard UI, which shows them as rich text with <br>
        QString plain(QString text)
        {
            return text.replace(QLatin1String("<br>"), QLatin1String("\n"), Qt::CaseInsensitive)
                .replace(QLatin1String("<br/>"), QLatin1String("\n"), Qt::CaseInsensitive)
                .replace(QLatin1String("<br />"), QLatin1String("\n"), Qt::CaseInsensitive);
        }

        MessageBox::Button ask(const char* kind,
                               QWidget* parent,
                               const QString& title,
                               const QString& text,
                               MessageBox::Buttons buttons,
                               MessageBox::Button defaultButton)
        {
            const bool isQuestion = qstrcmp(kind, "question") == 0;
            const bool isWarning = qstrcmp(kind, "warning") == 0;
            const bool isCritical = qstrcmp(kind, "critical") == 0;
            auto standard = [&] {
                if (isQuestion) {
                    return MessageBox::question(parent, title, text, buttons, defaultButton);
                }
                if (isWarning) {
                    return MessageBox::warning(parent, title, text, buttons, defaultButton);
                }
                if (isCritical) {
                    return MessageBox::critical(parent, title, text, buttons, defaultButton);
                }
                return MessageBox::information(parent, title, text, buttons, defaultButton);
            };
            if (s_useStandard) {
                return standard();
            }
            QuickMessageDialog dialog(parent, QString::fromLatin1(kind), title, plain(text), buttons, defaultButton);
            if (!dialog.isReady()) {
                // The scene could not be loaded: never lose a question
                return standard();
            }
            dialog.exec();
            return dialog.answer();
        }
    } // namespace

    namespace QuickMessageBox
    {
        MessageBox::Button question(QWidget* parent,
                                    const QString& title,
                                    const QString& text,
                                    MessageBox::Buttons buttons,
                                    MessageBox::Button defaultButton)
        {
            return ask("question", parent, title, text, buttons, defaultButton);
        }

        MessageBox::Button warning(QWidget* parent,
                                   const QString& title,
                                   const QString& text,
                                   MessageBox::Buttons buttons,
                                   MessageBox::Button defaultButton)
        {
            return ask("warning", parent, title, text, buttons, defaultButton);
        }

        MessageBox::Button critical(QWidget* parent,
                                    const QString& title,
                                    const QString& text,
                                    MessageBox::Buttons buttons,
                                    MessageBox::Button defaultButton)
        {
            return ask("critical", parent, title, text, buttons, defaultButton);
        }

        MessageBox::Button information(QWidget* parent,
                                       const QString& title,
                                       const QString& text,
                                       MessageBox::Buttons buttons,
                                       MessageBox::Button defaultButton)
        {
            return ask("information", parent, title, text, buttons, defaultButton);
        }

        void setUseStandard(bool standard)
        {
            s_useStandard = standard;
        }
    } // namespace QuickMessageBox

    QuickMessageDialog::QuickMessageDialog(QWidget* parent,
                                           const QString& kind,
                                           const QString& title,
                                           const QString& text,
                                           MessageBox::Buttons buttons,
                                           MessageBox::Button defaultButton)
        : QDialog(parent ? parent->window() : nullptr)
        , m_kind(kind)
        , m_title(title)
        , m_text(text)
        , m_offered(buttons)
    {
        setObjectName(QStringLiteral("modernQuickMessageDialog"));
        // The title is the heading of the page; the window keeps its native frame, as the generator window
        setWindowTitle(QStringLiteral("KeePassXC"));
        setWindowFlag(Qt::WindowContextHelpButtonHint, false);

        QVariantMap primary;
        for (const auto& def : Defs) {
            if (!(buttons & def.button)) {
                continue;
            }
            const QVariantMap item{{QStringLiteral("id"), static_cast<int>(def.button)},
                                   {QStringLiteral("text"), tr(def.text)},
                                   {QStringLiteral("primary"), def.button == defaultButton},
                                   {QStringLiteral("destructive"), def.destructive}};
            if (def.button == defaultButton) {
                primary = item;
            } else {
                m_buttons << item;
            }
        }
        if (!primary.isEmpty()) {
            m_buttons << primary;
        }
        for (const auto candidate : {MessageBox::Cancel, MessageBox::No, MessageBox::Close}) {
            if (buttons & candidate) {
                m_escape = candidate;
                break;
            }
        }
        if (m_escape == MessageBox::NoButton && m_buttons.size() == 1) {
            m_escape = static_cast<MessageBox::Button>(m_buttons.first().toMap().value(QStringLiteral("id")).toInt());
        }

        m_panel = new QuickPanel(QStringLiteral("MessageDialog.qml"), {{QStringLiteral("dialog"), this}}, this);
        auto layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->addWidget(m_panel);
        setFixedWidth(DialogWidth);
        resize(DialogWidth, 220);
    }

    bool QuickMessageDialog::isReady() const
    {
        return m_panel && m_panel->rootItem();
    }

    QString QuickMessageDialog::kind() const
    {
        return m_kind;
    }

    QString QuickMessageDialog::title() const
    {
        return m_title;
    }

    QString QuickMessageDialog::text() const
    {
        return m_text;
    }

    QVariantList QuickMessageDialog::buttons() const
    {
        return m_buttons;
    }

    MessageBox::Button QuickMessageDialog::answer() const
    {
        return m_answer;
    }

    void QuickMessageDialog::choose(int id)
    {
        // Only a button this prompt offers
        const auto button = static_cast<MessageBox::Button>(static_cast<quint64>(id));
        if (button == MessageBox::NoButton || !(m_offered & button)) {
            return;
        }
        m_answer = button;
        accept();
    }

    void QuickMessageDialog::dismiss()
    {
        if (m_escape != MessageBox::NoButton) {
            m_answer = m_escape;
            reject();
        }
    }

    void QuickMessageDialog::fitHeight(int height)
    {
        if (height > 0) {
            setFixedHeight(height);
        }
    }

    // Closing the window is Escape; a prompt that has to be answered stays
    void QuickMessageDialog::closeEvent(QCloseEvent* event)
    {
        if (m_answer == MessageBox::NoButton) {
            if (m_escape == MessageBox::NoButton) {
                event->ignore();
                return;
            }
            m_answer = m_escape;
        }
        QDialog::closeEvent(event);
    }

    void QuickMessageDialog::keyPressEvent(QKeyEvent* event)
    {
        if (event->key() == Qt::Key_Escape) {
            dismiss();
            event->accept();
            return;
        }
        QDialog::keyPressEvent(event);
    }
} // namespace ModernUI
