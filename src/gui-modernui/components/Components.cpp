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

#include "Components.h"

#include <QAction>
#include <QEvent>
#include <QFile>
#include <QFrame>
#include <QHash>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QPushButton>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include "core/Entry.h"
#include "gui-modernui/theme/Appearance.h"
#include "gui/Icons.h"
#include "gui/KMessageWidget.h"
#include "gui/MainWindow.h"
#include "gui/PasswordGeneratorWidget.h"

namespace ModernUI
{
    QString shortcutToolTip(const QString& text, const QString& actionObjectName)
    {
        auto mainWindow = getMainWindow();
        auto action = mainWindow ? mainWindow->findChild<QAction*>(actionObjectName) : nullptr;
        if (!action || action->shortcut().isEmpty()) {
            return text;
        }
        return QStringLiteral("%1 (%2)").arg(text, action->shortcut().toString(QKeySequence::NativeText));
    }

    namespace
    {
        const char* IconNameProperty = "modernIconName";
    }

    void setRole(QWidget* widget, const QString& role)
    {
        widget->setProperty("modernRole", role);
    }

    namespace
    {
        // KeePassXC icon names used by Modern widgets -> Modern line icon (resources/icons)
        const QHash<QString, QString>& iconAliases()
        {
            static const QHash<QString, QString> aliases = {
                {QStringLiteral("username-copy"), QStringLiteral("user")},
                {QStringLiteral("password-copy"), QStringLiteral("key")},
                {QStringLiteral("totp-copy"), QStringLiteral("copy")},
                {QStringLiteral("url-copy"), QStringLiteral("copy")},
                {QStringLiteral("clipboard-text"), QStringLiteral("copy")},
                {QStringLiteral("attributes-copy"), QStringLiteral("copy")},
                {QStringLiteral("web"), QStringLiteral("external")},
                {QStringLiteral("password-show-on"), QStringLiteral("eye")},
                {QStringLiteral("password-show-off"), QStringLiteral("eye-off")},
                {QStringLiteral("entry-edit"), QStringLiteral("pencil")},
                {QStringLiteral("entry-new"), QStringLiteral("plus")},
                {QStringLiteral("group-new"), QStringLiteral("folder-plus")},
                {QStringLiteral("database-lock"), QStringLiteral("lock")},
                {QStringLiteral("system-search"), QStringLiteral("search")},
                {QStringLiteral("database-search"), QStringLiteral("search")},
                {QStringLiteral("health"), QStringLiteral("activity")},
                {QStringLiteral("database-settings"), QStringLiteral("sliders")},
                {QStringLiteral("configure"), QStringLiteral("gear")},
                {QStringLiteral("sort-alphabetical-ascending"), QStringLiteral("sort")},
                {QStringLiteral("document-open"), QStringLiteral("folder-open")},
                {QStringLiteral("document-save"), QStringLiteral("save")},
                {QStringLiteral("password-generator"), QStringLiteral("dice")},
                {QStringLiteral("totp"), QStringLiteral("clock")},
                {QStringLiteral("paperclip"), QStringLiteral("paperclip")},
            };
            return aliases;
        }

        QString modernIconPath(const QString& name)
        {
            Theme::ensureResources();
            const auto resolved = iconAliases().value(name, name);
            const auto path = QStringLiteral(":/modernui/icons/%1.svg").arg(resolved);
            return QFile::exists(path) ? path : QString();
        }
    } // namespace

    namespace
    {
        // A curated set of hues keeps avatars harmonious instead of arbitrary rainbow colors
        constexpr int AvatarHues[] = {152, 172, 196, 214, 232, 262, 290, 330, 8, 24, 38};

        int avatarHue(const QString& title)
        {
            const auto count = static_cast<uint>(std::size(AvatarHues));
            return AvatarHues[qHash(title.trimmed().toLower()) % count];
        }

        QString avatarInitial(const QString& title)
        {
            for (const auto& ch : title) {
                if (ch.isLetterOrNumber()) {
                    return QString(ch).toUpper();
                }
            }
            return QStringLiteral("·");
        }
    } // namespace

    void
    paintEntryAvatar(QPainter* painter, const QRect& rect, const Entry* entry, const QString& title, const Theme& theme)
    {
        const auto& appearance = Appearance::current();
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        qreal radius = rect.width() * 0.28;
        if (appearance.corners == Corners::Square) {
            radius = 3;
        } else if (appearance.corners == Corners::Round) {
            radius = rect.width() / 2.0; // circle
        }
        QPainterPath tile;
        tile.addRoundedRect(QRectF(rect), radius, radius);

        const bool customIcon = entry && !entry->iconUuid().isNull() && entry->database();
        const bool builtInIcon = entry && !customIcon && appearance.avatarStyle == AvatarStyle::Icons;
        if (customIcon || builtInIcon) {
            QColor fill = theme.colors().textPrimary;
            fill.setAlphaF(theme.isDark() ? 0.08 : 0.05);
            painter->fillPath(tile, fill);
            const int iconSize = qRound(rect.width() * 0.62);
            const QRect iconRect(
                rect.center().x() - iconSize / 2 + 1, rect.center().y() - iconSize / 2 + 1, iconSize, iconSize);
            // Built-in icons come with the standard expired badge
            const auto pixmap = customIcon
                                    ? Icons::customIconPixmap(entry->database(), entry->iconUuid(), IconSize::Large)
                                    : Icons::entryIconPixmap(entry, IconSize::Large);
            painter->drawPixmap(iconRect, pixmap);
        } else {
            const int hue = avatarHue(title);
            const QColor background =
                theme.isDark() ? QColor::fromHslF(hue / 360.0, 0.32, 0.24) : QColor::fromHslF(hue / 360.0, 0.58, 0.91);
            const QColor foreground =
                theme.isDark() ? QColor::fromHslF(hue / 360.0, 0.62, 0.76) : QColor::fromHslF(hue / 360.0, 0.56, 0.32);
            painter->fillPath(tile, background);
            QFont font = Theme::font(TextStyle::BodyStrong);
            font.setPixelSize(qMax(10, qRound(rect.height() * 0.42)));
            font.setWeight(QFont::DemiBold);
            painter->setFont(font);
            painter->setPen(foreground);
            painter->drawText(rect, Qt::AlignCenter, avatarInitial(title));
        }

        if (entry && entry->isExpired() && !builtInIcon) {
            const qreal d = qMax(8.0, rect.width() * 0.3);
            const QRectF badge(rect.right() - d + 2, rect.bottom() - d + 2, d, d);
            painter->setPen(QPen(theme.colors().content, 2));
            painter->setBrush(theme.colors().error);
            painter->drawEllipse(badge);
        }
        painter->restore();
    }

    QPixmap
    entryAvatarPixmap(const Entry* entry, const QString& title, int size, const Theme& theme, qreal devicePixelRatio)
    {
        QPixmap pixmap(QSize(size, size) * devicePixelRatio);
        pixmap.setDevicePixelRatio(devicePixelRatio);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        paintEntryAvatar(&painter, QRect(0, 0, size, size), entry, title, theme);
        return pixmap;
    }

    namespace
    {
        const auto MessageMarker = QStringLiteral("/* modernui */");

        class MessageWidgetStyler : public QObject
        {
        public:
            MessageWidgetStyler(KMessageWidget* widget, QFrame* content)
                : QObject(widget)
                , m_widget(widget)
                , m_content(content)
            {
                widget->installEventFilter(this);
                content->installEventFilter(this);
                QObject::connect(Appearance::notifier(), &AppearanceNotifier::changed, this, [this] { apply(); });
                apply();
            }

        protected:
            bool eventFilter(QObject* watched, QEvent* event) override
            {
                if (watched == m_widget
                    && (event->type() == QEvent::PaletteChange || event->type() == QEvent::ApplicationPaletteChange)) {
                    // Theme switch: isDarkTheme() is updated after the palette change
                    QTimer::singleShot(0, this, [this] { apply(); });
                }
                if ((watched == m_widget && event->type() == QEvent::Show)
                    || (watched == m_content && event->type() == QEvent::StyleChange && m_content
                        && !m_content->styleSheet().startsWith(MessageMarker))) {
                    apply();
                }
                return QObject::eventFilter(watched, event);
            }

        private:
            void apply()
            {
                if (!m_widget || !m_content) {
                    return;
                }
                const auto theme = Theme::current();
                const auto& c = theme.colors();
                QColor surface = c.surface;
                QColor edge = c.accent;
                switch (m_widget->messageType()) {
                case KMessageWidget::Warning:
                    surface = c.warningSurface;
                    edge = c.warning;
                    break;
                case KMessageWidget::Error:
                    surface = c.errorSurface;
                    edge = c.error;
                    break;
                case KMessageWidget::Positive:
                    edge = c.success;
                    break;
                case KMessageWidget::Information:
                    break;
                }
                m_content->setStyleSheet(
                    MessageMarker
                    + QStringLiteral(".QFrame { background-color: %1; border: 1px solid %2; border-left: 3px solid %3;"
                                     " border-radius: %6px; margin: 8px 14px 2px 14px; padding: 4px 6px; }"
                                     ".QLabel { color: %4; background-color: transparent; }"
                                     "QToolButton { color: %4; background-color: transparent; border: 1px solid %2;"
                                     " border-radius: %7px; padding: 3px 10px; }"
                                     "QToolButton:hover { background-color: %5; }")
                          .arg(surface.name(),
                               c.border.name(),
                               edge.name(),
                               c.textPrimary.name(),
                               c.surfaceHover.name(),
                               QString::number(Appearance::current().radius(10)),
                               QString::number(Appearance::current().radius(Metrics::RadiusSm))));
                // Close button: retint to the Modern text color (KMessageWidget tints it for the application palette)
                for (auto button : m_content->findChildren<QToolButton*>(QString(), Qt::FindDirectChildrenOnly)) {
                    if (button->text().isEmpty()) {
                        button->setIcon(themedIcon(QStringLiteral("message-close"), c.textSecondary));
                        button->setStyleSheet(QStringLiteral("QToolButton { border: none; background: transparent; }"));
                    }
                }
            }

            QPointer<KMessageWidget> m_widget;
            QPointer<QFrame> m_content;
        };
    } // namespace

    void styleMessageWidgets(QWidget* root)
    {
        if (!root) {
            return;
        }
        auto widgets = root->findChildren<KMessageWidget*>();
        if (auto self = qobject_cast<KMessageWidget*>(root)) {
            widgets << self;
        }
        for (auto widget : widgets) {
            if (widget->property("modernStyled").toBool()) {
                continue;
            }
            auto content = widget->findChild<QFrame*>(QString(), Qt::FindDirectChildrenOnly);
            if (!content) {
                continue;
            }
            widget->setProperty("modernStyled", true);
            new MessageWidgetStyler(widget, content);
        }
    }

    QIcon themedIcon(const QString& name, const QColor& color)
    {
        const auto path = modernIconPath(name);
        if (path.isEmpty()) {
            return icons()->icon(name, true, color);
        }

        static QHash<QString, QIcon> cache;
        const auto key = path + QLatin1Char('|') + color.name(QColor::HexArgb);
        if (auto it = cache.constFind(key); it != cache.constEnd()) {
            return it.value();
        }

        // Tint the black line art to the token color, at 1x and 2x for crisp Retina rendering
        const QIcon source(path);
        QIcon tinted;
        for (int size : {12, 14, 16, 18, 20, 24, 32, 48}) {
            for (qreal dpr : {1.0, 2.0}) {
                QPixmap pixmap = source.pixmap(QSize(size, size), dpr);
                if (pixmap.isNull()) {
                    continue;
                }
                QPainter painter(&pixmap);
                painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
                painter.fillRect(QRect(QPoint(0, 0), pixmap.deviceIndependentSize().toSize()), color);
                painter.end();
                tinted.addPixmap(pixmap);
            }
        }
        cache.insert(key, tinted);
        return tinted;
    }

    QLabel* createLabel(const QString& text, const QString& role, TextStyle style, QWidget* parent)
    {
        auto label = new QLabel(text, parent);
        label->setTextFormat(Qt::PlainText);
        label->setFont(Theme::font(style));
        setRole(label, role);
        return label;
    }

    QToolButton* createIconButton(const QString& iconName, const QString& accessibleName, QWidget* parent)
    {
        auto button = new QToolButton(parent);
        setRole(button, QStringLiteral("icon"));
        button->setProperty(IconNameProperty, iconName);
        button->setIcon(themedIcon(iconName, Theme::current().colors().textSecondary));
        button->setIconSize({Metrics::IconSm, Metrics::IconSm});
        button->setToolTip(accessibleName);
        button->setAccessibleName(accessibleName);
        button->setFocusPolicy(Qt::TabFocus);
        button->setCursor(Qt::PointingHandCursor);
        button->setAutoRaise(true);
        return button;
    }

    QPushButton* createButton(const QString& text, const QString& role, QWidget* parent)
    {
        auto button = new QPushButton(text, parent);
        setRole(button, role);
        button->setFont(Theme::font(role == QLatin1String("primary") ? TextStyle::BodyStrong : TextStyle::Body));
        button->setCursor(Qt::PointingHandCursor);
        button->setFocusPolicy(Qt::TabFocus);
        return button;
    }

    QPushButton* createNavButton(const QString& iconName, const QString& text, QWidget* parent)
    {
        auto button = new QPushButton(text, parent);
        setRole(button, QStringLiteral("nav"));
        button->setProperty(IconNameProperty, iconName);
        button->setIcon(themedIcon(iconName, Theme::current().colors().textSecondary));
        button->setIconSize({Metrics::IconSm, Metrics::IconSm});
        button->setFont(Theme::font(TextStyle::Body));
        button->setFlat(true);
        button->setFocusPolicy(Qt::TabFocus);
        button->setCursor(Qt::PointingHandCursor);
        return button;
    }

    QFrame* createDivider(QWidget* parent)
    {
        auto line = new QFrame(parent);
        setRole(line, QStringLiteral("divider"));
        line->setFrameShape(QFrame::NoFrame);
        line->setFixedHeight(1);
        return line;
    }

    void stylePasswordGenerator(QWidget* generator, const Theme& theme, bool card)
    {
        if (!generator) {
            return;
        }
        // Properties first, so the selectors match when the sheet polishes the widget
        generator->setProperty("modernPage", true);
        generator->setProperty("modernCard", card);
        generator->setAttribute(Qt::WA_StyledBackground);
        if (card && generator->layout()) {
            generator->layout()->setContentsMargins(
                Metrics::SpaceXl, Metrics::SpaceXl, Metrics::SpaceXl, Metrics::SpaceLg);
        }
        const auto sheet = theme.styleSheet();
        if (generator->styleSheet() != sheet) {
            generator->setStyleSheet(sheet);
        }
    }

    namespace
    {
        class GeneratorPopupStyler : public QObject
        {
        public:
            explicit GeneratorPopupStyler(QWidget* passwordWidget)
                : QObject(passwordWidget)
            {
                setObjectName(QStringLiteral("modernGeneratorPopupStyler"));
                passwordWidget->installEventFilter(this);
            }

        protected:
            bool eventFilter(QObject* watched, QEvent* event) override
            {
                if (event->type() == QEvent::ChildPolished) {
                    auto child = static_cast<QChildEvent*>(event)->child();
                    if (auto generator = qobject_cast<PasswordGeneratorWidget*>(child)) {
                        if (!generator->property("modernPage").toBool()) {
                            stylePasswordGenerator(generator, Theme::current(), false);
                        }
                    }
                }
                return QObject::eventFilter(watched, event);
            }
        };
    } // namespace

    void styleGeneratorPopups(QWidget* passwordWidget)
    {
        if (passwordWidget
            && !passwordWidget->findChild<QObject*>(QStringLiteral("modernGeneratorPopupStyler"),
                                                    Qt::FindDirectChildrenOnly)) {
            new GeneratorPopupStyler(passwordWidget);
        }
    }

    void refreshIcons(QWidget* root, const Theme& theme)
    {
        const auto buttons = root->findChildren<QAbstractButton*>();
        for (auto button : buttons) {
            const auto name = button->property(IconNameProperty).toString();
            if (!name.isEmpty()) {
                button->setIcon(themedIcon(name, theme.colors().textSecondary));
            }
        }
    }

    EmptyState::EmptyState(QWidget* parent)
        : QWidget(parent)
        , m_icon(new QLabel(this))
        , m_title(createLabel({}, QStringLiteral("title"), TextStyle::Title, this))
        , m_message(createLabel({}, QStringLiteral("secondary"), TextStyle::Body, this))
        , m_action(createButton({}, QStringLiteral("secondary"), this))
        , m_theme(Theme::current())
    {
        auto layout = new QVBoxLayout(this);
        layout->setContentsMargins(Metrics::SpaceXl, Metrics::SpaceXl, Metrics::SpaceXl, Metrics::SpaceXl);
        layout->setSpacing(Metrics::SpaceSm);
        layout->addStretch(1);
        layout->addWidget(m_icon, 0, Qt::AlignHCenter);
        layout->addSpacing(Metrics::SpaceXs);
        // Full-width labels with centered text: an AlignHCenter item would get the word-wrapped
        // label's narrow size hint and cut the message.
        layout->addWidget(m_title);
        layout->addWidget(m_message);
        layout->addSpacing(Metrics::SpaceSm);
        layout->addWidget(m_action, 0, Qt::AlignHCenter);
        layout->addStretch(2);

        m_action->hide();
        connect(m_action, &QPushButton::clicked, this, [this] {
            if (m_callback) {
                m_callback();
            }
        });

        m_title->setAlignment(Qt::AlignHCenter);
        m_message->setAlignment(Qt::AlignHCenter);
        m_message->setWordWrap(true);
        m_icon->setAccessibleName({});
    }

    void EmptyState::setContent(const QString& iconName, const QString& title, const QString& message)
    {
        m_iconName = iconName;
        m_title->setText(title);
        m_message->setText(message);
        m_message->setVisible(!message.isEmpty());
        setAction({}, {});
        applyTheme(m_theme);
    }

    void EmptyState::setAction(const QString& text, std::function<void()> callback, bool enabled)
    {
        m_callback = std::move(callback);
        m_action->setText(text);
        m_action->setEnabled(enabled);
        m_action->setVisible(!text.isEmpty());
    }

    QPushButton* EmptyState::actionButton() const
    {
        return m_action;
    }

    void EmptyState::applyTheme(const Theme& theme)
    {
        m_theme = theme;
        if (m_iconName.isEmpty()) {
            return;
        }
        // The icon sits in a soft accent-tinted disc, which reads as an intentional illustration
        // rather than a missing image.
        constexpr int Disc = 76;
        constexpr int Glyph = 32;
        const qreal dpr = qMax<qreal>(2.0, devicePixelRatioF());
        QPixmap pixmap(QSize(Disc, Disc) * dpr);
        pixmap.setDevicePixelRatio(dpr);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing);
        QColor disc = theme.colors().accent;
        disc.setAlphaF(theme.isDark() ? 0.18 : 0.10);
        painter.setPen(Qt::NoPen);
        painter.setBrush(disc);
        painter.drawEllipse(QRectF(0, 0, Disc, Disc));
        const auto glyph = themedIcon(m_iconName, theme.colors().accent).pixmap(QSize(Glyph, Glyph), dpr);
        painter.drawPixmap(QRect((Disc - Glyph) / 2, (Disc - Glyph) / 2, Glyph, Glyph), glyph);
        painter.end();
        m_icon->setPixmap(pixmap);
    }
} // namespace ModernUI
