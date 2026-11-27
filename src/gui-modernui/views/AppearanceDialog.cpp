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

#include "AppearanceDialog.h"

#include <QAction>
#include <QButtonGroup>
#include <QCheckBox>
#include <QColorDialog>
#include <QConicalGradient>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QStackedWidget>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include "core/Config.h"
#include "gui-modernui/components/Components.h"
#include "gui-modernui/theme/Theme.h"
#include "gui-modernui/theme/ThemeFiles.h"
#include "gui/Application.h"

namespace ModernUI
{
    namespace
    {
        constexpr int SwatchSize = 30;
        constexpr QSize PalettePreviewSize(96, 60);

        QIcon makeIcon(const QSize& size, const std::function<void(QPainter&)>& paint)
        {
            QIcon icon;
            for (const qreal dpr : {1.0, 2.0}) {
                QPixmap pixmap(size * dpr);
                pixmap.setDevicePixelRatio(dpr);
                pixmap.fill(Qt::transparent);
                QPainter painter(&pixmap);
                painter.setRenderHint(QPainter::Antialiasing);
                paint(painter);
                painter.end();
                icon.addPixmap(pixmap);
            }
            return icon;
        }

        QIcon swatchIcon(const QColor& color, bool checked, const Theme& theme)
        {
            return makeIcon({SwatchSize, SwatchSize}, [&](QPainter& painter) {
                const QRectF outer(1, 1, SwatchSize - 2, SwatchSize - 2);
                if (checked) {
                    // Selected: ring in the swatch color around a smaller dot
                    painter.setPen(QPen(color, 2));
                    painter.setBrush(Qt::NoBrush);
                    painter.drawEllipse(outer.adjusted(1, 1, -1, -1));
                    painter.setPen(Qt::NoPen);
                    painter.setBrush(color);
                    painter.drawEllipse(outer.adjusted(5, 5, -5, -5));
                } else {
                    painter.setPen(Qt::NoPen);
                    painter.setBrush(color);
                    painter.drawEllipse(outer.adjusted(3, 3, -3, -3));
                    QColor edge = theme.colors().textPrimary;
                    edge.setAlphaF(0.10);
                    painter.setPen(QPen(edge, 1));
                    painter.setBrush(Qt::NoBrush);
                    painter.drawEllipse(outer.adjusted(3.5, 3.5, -3.5, -3.5));
                }
            });
        }

        // "Any color" swatch: a hue wheel ring; filled with the custom color once one is chosen
        QIcon customSwatchIcon(const QColor& custom, bool checked, const Theme& theme)
        {
            return makeIcon({SwatchSize, SwatchSize}, [&](QPainter& painter) {
                const QRectF ring(4, 4, SwatchSize - 8, SwatchSize - 8);
                QConicalGradient wheel(ring.center(), 90);
                for (int i = 0; i <= 6; ++i) {
                    wheel.setColorAt(i / 6.0, QColor::fromHsvF((i % 6) / 6.0, 0.62, 0.92));
                }
                painter.setPen(QPen(QBrush(wheel), checked ? 2.5 : 3));
                painter.setBrush(Qt::NoBrush);
                painter.drawEllipse(checked ? ring.adjusted(-2, -2, 2, 2) : ring);
                if (custom.isValid()) {
                    painter.setPen(Qt::NoPen);
                    painter.setBrush(custom);
                    painter.drawEllipse(ring.adjusted(4, 4, -4, -4));
                } else {
                    painter.setPen(QPen(theme.colors().textSecondary, 1.5, Qt::SolidLine, Qt::RoundCap));
                    const auto c = ring.center();
                    painter.drawLine(QPointF(c.x() - 4, c.y()), QPointF(c.x() + 4, c.y()));
                    painter.drawLine(QPointF(c.x(), c.y() - 4), QPointF(c.x(), c.y() + 4));
                }
            });
        }

        QIcon chipIcon(const QColor& color, const Theme& theme)
        {
            return makeIcon({18, 18}, [&](QPainter& painter) {
                QColor edge = theme.colors().textPrimary;
                edge.setAlphaF(0.18);
                painter.setPen(QPen(edge, 1));
                painter.setBrush(color);
                painter.drawRoundedRect(QRectF(0.5, 0.5, 17, 17), 5, 5);
            });
        }

        // Miniature of the window in a palette: top bar, sidebar, list, details with a card
        QIcon palettePreview(const PalettePreset& preset, bool dark, bool checked, const Theme& theme)
        {
            const auto base = dark ? Theme::dark().colors() : Theme::light().colors();
            const auto& map = dark ? preset.dark : preset.light;
            auto color = [&](ColorRole role, const QColor& fallback) { return map.value(role, fallback); };
            const QColor top = color(ColorRole::TopBar, base.content);
            const QColor side = color(ColorRole::Sidebar, base.sidebar);
            const QColor list = color(ColorRole::List, base.content);
            const QColor details = color(ColorRole::Details, base.content);
            const QColor card = color(ColorRole::Cards, base.surface);
            const QColor accent = theme.colors().accent;
            return makeIcon(PalettePreviewSize, [&](QPainter& painter) {
                const QRectF frame(1.5, 1.5, PalettePreviewSize.width() - 3, PalettePreviewSize.height() - 3);
                QPainterPath clip;
                clip.addRoundedRect(frame, 8, 8);
                painter.save();
                painter.setClipPath(clip);
                const qreal w = frame.width();
                const qreal h = frame.height();
                const qreal topH = h * 0.18;
                painter.fillRect(QRectF(frame.left(), frame.top(), w, topH), top);
                painter.fillRect(QRectF(frame.left(), frame.top() + topH, w * 0.26, h - topH), side);
                painter.fillRect(QRectF(frame.left() + w * 0.26, frame.top() + topH, w * 0.32, h - topH), list);
                painter.fillRect(QRectF(frame.left() + w * 0.58, frame.top() + topH, w * 0.42, h - topH), details);
                painter.setPen(Qt::NoPen);
                painter.setBrush(card);
                painter.drawRoundedRect(
                    QRectF(frame.left() + w * 0.63, frame.top() + topH + h * 0.16, w * 0.32, h * 0.36), 3, 3);
                painter.setBrush(accent);
                painter.drawRoundedRect(
                    QRectF(frame.right() - w * 0.2, frame.top() + topH * 0.28, w * 0.15, topH * 0.44), 2, 2);
                // Selected row in the list
                QColor selected = accent;
                selected.setAlphaF(0.22);
                painter.setBrush(selected);
                painter.drawRoundedRect(
                    QRectF(frame.left() + w * 0.28, frame.top() + topH + h * 0.12, w * 0.28, h * 0.12), 2, 2);
                painter.restore();
                QColor edge = checked ? accent : theme.colors().textPrimary;
                if (!checked) {
                    edge.setAlphaF(0.14);
                }
                painter.setPen(QPen(edge, checked ? 2 : 1));
                painter.setBrush(Qt::NoBrush);
                painter.drawRoundedRect(frame, 8, 8);
            });
        }

        QLabel* sectionTitle(const QString& text, QWidget* parent)
        {
            return createLabel(text, QStringLiteral("sectionLabel"), TextStyle::SectionLabel, parent);
        }

        QLabel* hintLabel(const QString& text, QWidget* parent)
        {
            auto hint = createLabel(text, QStringLiteral("caption"), TextStyle::Caption, parent);
            hint->setWordWrap(true);
            return hint;
        }

        QVBoxLayout* pageLayout(QWidget* page)
        {
            auto layout = new QVBoxLayout(page);
            layout->setContentsMargins(0, 0, 0, 0);
            layout->setSpacing(Metrics::SpaceSm);
            return layout;
        }

        bool appIsDark()
        {
            return kpxcApp && kpxcApp->isDarkTheme();
        }
    } // namespace

    AppearanceDialog::AppearanceDialog(QWidget* parent)
        : QDialog(parent)
        , m_previewTimer(new QTimer(this))
    {
        setObjectName(QStringLiteral("modernAppearanceDialog"));
        setWindowTitle(tr("Appearance"));
        setAttribute(Qt::WA_StyledBackground);
        setMinimumWidth(500);

        // Live preview while dragging in the color picker, without restyling on every mouse move
        m_previewTimer->setSingleShot(true);
        m_previewTimer->setInterval(70);
        connect(m_previewTimer, &QTimer::timeout, this, [this] {
            if (m_pendingPreview) {
                m_pendingPreview();
            }
        });

        auto outer = new QVBoxLayout(this);
        outer->setContentsMargins(0, 0, 0, 0);
        outer->setSpacing(0);

        auto content = new QWidget(this);
        content->setObjectName(QStringLiteral("modernAppearanceContent"));
        auto layout = new QVBoxLayout(content);
        layout->setContentsMargins(Metrics::SpaceXl + 4, Metrics::SpaceXl, Metrics::SpaceXl + 4, Metrics::SpaceLg);
        layout->setSpacing(Metrics::SpaceSm);
        outer->addWidget(content);

        layout->addWidget(createLabel(tr("Appearance"), QStringLiteral("headline"), TextStyle::Headline, content));
        auto subtitle = createLabel(tr("Personalize the Modern interface. Changes apply immediately."),
                                    QStringLiteral("secondary"),
                                    TextStyle::Body,
                                    content);
        subtitle->setWordWrap(true);
        layout->addWidget(subtitle);
        layout->addSpacing(Metrics::SpaceSm);

        // Tabs as a segmented control
        auto tabs = new QWidget(content);
        tabs->setObjectName(QStringLiteral("modernAppearanceTabs"));
        tabs->setProperty("modernRole", QStringLiteral("segmented"));
        tabs->setAttribute(Qt::WA_StyledBackground);
        auto tabsRow = new QHBoxLayout(tabs);
        tabsRow->setContentsMargins(3, 3, 3, 3);
        tabsRow->setSpacing(2);
        m_pageGroup = new QButtonGroup(this);
        const QStringList tabNames = {tr("General"), tr("Colors"), tr("Custom theme")};
        for (int i = 0; i < tabNames.size(); ++i) {
            auto button = new QPushButton(tabNames.at(i), tabs);
            button->setObjectName(QStringLiteral("modernAppearanceTab_%1").arg(i));
            button->setProperty("modernRole", QStringLiteral("segment"));
            button->setCheckable(true);
            button->setFlat(true);
            button->setFont(Theme::font(TextStyle::Body));
            button->setCursor(Qt::PointingHandCursor);
            button->setFocusPolicy(Qt::TabFocus);
            m_pageGroup->addButton(button, i);
            tabsRow->addWidget(button, 1);
        }
        layout->addWidget(tabs);
        layout->addSpacing(Metrics::SpaceMd);

        m_pages = new QStackedWidget(content);
        m_pages->setObjectName(QStringLiteral("modernAppearancePages"));
        m_pages->addWidget(buildGeneralPage());
        m_pages->addWidget(buildColorsPage());
        m_pages->addWidget(buildCustomThemePage());
        layout->addWidget(m_pages, 1);
        connect(m_pageGroup, &QButtonGroup::idClicked, m_pages, &QStackedWidget::setCurrentIndex);
        m_pageGroup->button(0)->setChecked(true);
        layout->addSpacing(Metrics::SpaceLg);

        // Footer
        auto footer = new QHBoxLayout();
        auto reset = createButton(tr("Reset to Defaults"), QStringLiteral("link"), content);
        reset->setObjectName(QStringLiteral("modernResetAppearance"));
        connect(reset, &QPushButton::clicked, this, &AppearanceDialog::resetToDefaults);
        footer->addWidget(reset);
        // Theme files: share a complete look (colors, accent, shape) as a local file
        auto importTheme = createButton(tr("Import Theme…"), QStringLiteral("link"), content);
        importTheme->setObjectName(QStringLiteral("modernImportTheme"));
        connect(importTheme, &QPushButton::clicked, this, [this] {
            if (ThemeFiles::importWithDialog(this)) {
                syncFromAppearance();
                applyTheme();
            }
        });
        footer->addWidget(importTheme);
        auto exportTheme = createButton(tr("Export Theme…"), QStringLiteral("link"), content);
        exportTheme->setObjectName(QStringLiteral("modernExportTheme"));
        connect(exportTheme, &QPushButton::clicked, this, [this] { ThemeFiles::exportWithDialog(this, {}); });
        footer->addWidget(exportTheme);
        footer->addStretch(1);
        auto done = createButton(tr("Done"), QStringLiteral("primary"), content);
        done->setObjectName(QStringLiteral("modernAppearanceDone"));
        done->setDefault(true);
        connect(done, &QPushButton::clicked, this, &QDialog::accept);
        footer->addWidget(done);
        layout->addLayout(footer);

        connect(Appearance::notifier(), &AppearanceNotifier::changed, this, [this] {
            syncFromAppearance();
            applyTheme();
        });
        // Closing (Done, Esc or the window) ends a mode preview
        connect(this, &QDialog::finished, this, &AppearanceDialog::endModePreview);
        syncFromAppearance();
        applyTheme();
    }

    QWidget* AppearanceDialog::buildGeneralPage()
    {
        auto page = new QWidget();
        page->setObjectName(QStringLiteral("modernAppearanceGeneral"));
        auto layout = pageLayout(page);

        m_modeGroup = addSegmented(
            layout, tr("Mode"), {tr("Automatic"), tr("Light"), tr("Dark")}, QStringLiteral("modernThemeMode"));
        connect(m_modeGroup, &QButtonGroup::idClicked, this, [this](int id) {
            // A deliberate choice replaces any temporary preview from the Colors tab
            m_themeBeforePreview.clear();
            setApplicationTheme(id == 1   ? QStringLiteral("light")
                                : id == 2 ? QStringLiteral("dark")
                                          : QStringLiteral("auto"));
        });

        layout->addWidget(sectionTitle(tr("Accent color"), page));
        auto swatches = new QHBoxLayout();
        swatches->setSpacing(Metrics::SpaceXs);
        m_accentGroup = new QButtonGroup(this);
        m_accentGroup->setExclusive(true);
        auto makeSwatch = [this, page](const QString& objectName, const QString& name) {
            auto button = new QToolButton(page);
            button->setObjectName(objectName);
            button->setProperty("modernRole", QStringLiteral("swatch"));
            button->setCheckable(true);
            button->setAutoRaise(true);
            button->setIconSize({SwatchSize, SwatchSize});
            button->setToolTip(name);
            button->setAccessibleName(tr("Accent color: %1").arg(name));
            button->setCursor(Qt::PointingHandCursor);
            button->setFocusPolicy(Qt::TabFocus);
            m_accentGroup->addButton(button);
            return button;
        };
        for (const auto& preset : Appearance::accentPresets()) {
            auto button = makeSwatch(QStringLiteral("modernAccent_") + preset.id, preset.name);
            m_accentButtons.insert(preset.id, button);
            swatches->addWidget(button);
            connect(button, &QToolButton::clicked, this, [id = preset.id] {
                auto appearance = Appearance::current();
                appearance.accent = id;
                appearance.save();
            });
        }
        m_customAccent = makeSwatch(QStringLiteral("modernAccent_custom"), tr("Custom color…"));
        swatches->addWidget(m_customAccent);
        connect(m_customAccent, &QToolButton::clicked, this, [this] {
            const auto previous = Appearance::current().accent;
            syncFromAppearance(); // keep the checked swatch until a color is chosen
            pickColor(
                tr("Accent Color"),
                Appearance::current().accentColor(appIsDark()),
                [this](const QColor& color) { setCustomAccent(color); },
                [previous] {
                    auto appearance = Appearance::current();
                    appearance.accent = previous;
                    appearance.save();
                });
        });
        swatches->addStretch(1);
        layout->addLayout(swatches);
        layout->addSpacing(Metrics::SpaceSm);

        m_densityGroup = addSegmented(
            layout, tr("Density"), {tr("Compact"), tr("Comfortable"), tr("Spacious")}, QStringLiteral("modernDensity"));
        m_cornersGroup = addSegmented(
            layout, tr("Corners"), {tr("Square"), tr("Rounded"), tr("Extra round")}, QStringLiteral("modernCorners"));
        m_avatarGroup = addSegmented(
            layout, tr("Entry icons"), {tr("Initials"), tr("Original icons")}, QStringLiteral("modernAvatar"));

        connect(m_densityGroup, &QButtonGroup::idClicked, this, [](int id) {
            auto appearance = Appearance::current();
            appearance.density = static_cast<Density>(id);
            appearance.save();
        });
        connect(m_cornersGroup, &QButtonGroup::idClicked, this, [](int id) {
            auto appearance = Appearance::current();
            appearance.corners = static_cast<Corners>(id);
            appearance.save();
        });
        connect(m_avatarGroup, &QButtonGroup::idClicked, this, [](int id) {
            auto appearance = Appearance::current();
            appearance.avatarStyle = static_cast<AvatarStyle>(id);
            appearance.save();
        });

        m_secondaryLine = new QCheckBox(tr("Show username or website below the entry title"), page);
        m_secondaryLine->setObjectName(QStringLiteral("modernSecondaryLine"));
        m_secondaryLine->setFont(Theme::font(TextStyle::Body));
        connect(m_secondaryLine, &QCheckBox::toggled, this, [this](bool checked) {
            if (m_syncing) {
                return;
            }
            auto appearance = Appearance::current();
            appearance.showSecondaryLine = checked;
            appearance.save();
        });
        layout->addWidget(m_secondaryLine);
        layout->addStretch(1);
        return page;
    }

    QWidget* AppearanceDialog::buildColorsPage()
    {
        auto page = new QWidget();
        page->setObjectName(QStringLiteral("modernAppearanceColors"));
        auto layout = pageLayout(page);

        // Which mode is being edited: colors are kept separately for light and dark
        auto modeRow = new QHBoxLayout();
        modeRow->addWidget(sectionTitle(tr("Palette"), page));
        modeRow->addStretch(1);
        auto modes = new QWidget(page);
        modes->setObjectName(QStringLiteral("modernColorMode"));
        modes->setProperty("modernRole", QStringLiteral("segmented"));
        modes->setAttribute(Qt::WA_StyledBackground);
        auto modesRow = new QHBoxLayout(modes);
        modesRow->setContentsMargins(2, 2, 2, 2);
        modesRow->setSpacing(2);
        m_editModeGroup = new QButtonGroup(this);
        const QStringList modeNames = {tr("Light mode"), tr("Dark mode")};
        for (int i = 0; i < modeNames.size(); ++i) {
            auto button = new QPushButton(modeNames.at(i), modes);
            button->setObjectName(QStringLiteral("modernColorMode_%1").arg(i));
            button->setProperty("modernRole", QStringLiteral("segment"));
            button->setProperty("modernSize", QStringLiteral("small"));
            button->setCheckable(true);
            button->setFlat(true);
            button->setFont(Theme::font(TextStyle::Caption));
            button->setCursor(Qt::PointingHandCursor);
            button->setFocusPolicy(Qt::TabFocus);
            m_editModeGroup->addButton(button, i);
            modesRow->addWidget(button);
        }
        // Shows the window in the mode being edited (temporary, restored when the panel closes)
        connect(m_editModeGroup, &QButtonGroup::idClicked, this, [this](int id) { previewMode(id == 1); });
        modeRow->addWidget(modes);
        layout->addLayout(modeRow);

        // Palettes
        auto palettes = new QHBoxLayout();
        palettes->setSpacing(Metrics::SpaceXs);
        m_paletteGroup = new QButtonGroup(this);
        m_paletteGroup->setExclusive(false); // "custom mix" leaves all unchecked
        for (const auto& preset : Appearance::palettePresets()) {
            auto button = new QToolButton(page);
            button->setObjectName(QStringLiteral("modernPalette_") + preset.id);
            button->setProperty("modernRole", QStringLiteral("paletteTile"));
            button->setCheckable(true);
            button->setAutoRaise(true);
            button->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
            button->setIconSize(PalettePreviewSize);
            button->setText(preset.name);
            button->setFont(Theme::font(TextStyle::Caption));
            button->setAccessibleName(tr("Palette: %1").arg(preset.name));
            button->setCursor(Qt::PointingHandCursor);
            button->setFocusPolicy(Qt::TabFocus);
            m_paletteGroup->addButton(button);
            m_paletteButtons.insert(preset.id, button);
            palettes->addWidget(button);
            connect(button, &QToolButton::clicked, this, [this, id = preset.id] { applyPalette(id); });
        }
        palettes->addStretch(1);
        layout->addLayout(palettes);
        layout->addSpacing(Metrics::SpaceMd);

        // One background color per area
        layout->addWidget(sectionTitle(tr("Area colors"), page));
        auto card = new QFrame(page);
        card->setProperty("modernRole", QStringLiteral("card"));
        card->setAttribute(Qt::WA_StyledBackground);
        auto cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(Metrics::SpaceMd, Metrics::SpaceXs, Metrics::SpaceSm, Metrics::SpaceXs);
        cardLayout->setSpacing(0);
        const auto roles = Appearance::colorRoles();
        for (int i = 0; i < roles.size(); ++i) {
            const auto role = roles.at(i);
            if (i > 0) {
                cardLayout->addWidget(createDivider(card));
            }
            auto row = new QHBoxLayout();
            row->setContentsMargins(0, Metrics::SpaceXs, 0, Metrics::SpaceXs);
            row->setSpacing(Metrics::SpaceXs);
            auto name = createLabel(Appearance::colorRoleName(role), QStringLiteral("value"), TextStyle::Body, card);
            row->addWidget(name, 1);
            auto chip = new QPushButton(card);
            chip->setObjectName(QStringLiteral("modernColor_%1").arg(static_cast<int>(role)));
            chip->setProperty("modernRole", QStringLiteral("colorChip"));
            chip->setFont(Theme::font(TextStyle::Mono));
            chip->setIconSize({18, 18});
            chip->setCursor(Qt::PointingHandCursor);
            chip->setFocusPolicy(Qt::TabFocus);
            chip->setAccessibleName(tr("Choose color: %1").arg(Appearance::colorRoleName(role)));
            m_colorButtons.insert(role, chip);
            row->addWidget(chip);
            auto reset = createIconButton(QStringLiteral("reset"), tr("Use the default color"), card);
            reset->setObjectName(QStringLiteral("modernColorReset_%1").arg(static_cast<int>(role)));
            m_colorResets.insert(role, reset);
            row->addWidget(reset);
            cardLayout->addLayout(row);

            connect(chip, &QPushButton::clicked, this, [this, role] {
                const bool dark = editsDarkColors();
                const auto previous = Appearance::current().panelColor(role, dark);
                const auto base = dark ? Theme::dark().colors() : Theme::light().colors();
                QColor initial = previous;
                if (!initial.isValid()) {
                    initial = role == ColorRole::Sidebar ? base.sidebar
                              : role == ColorRole::Cards ? base.surface
                                                         : base.content;
                }
                pickColor(
                    Appearance::colorRoleName(role),
                    initial,
                    [this, role](const QColor& color) { setPanelColor(role, color); },
                    [role, dark, previous] {
                        auto appearance = Appearance::current();
                        appearance.setPanelColor(role, dark, previous);
                        appearance.save();
                    });
            });
            connect(reset, &QToolButton::clicked, this, [this, role] { setPanelColor(role, {}); });
        }
        layout->addWidget(card);
        m_colorsHint = hintLabel({}, page);
        layout->addWidget(m_colorsHint);
        layout->addStretch(1);
        return page;
    }

    QWidget* AppearanceDialog::buildCustomThemePage()
    {
        auto page = new QWidget();
        page->setObjectName(QStringLiteral("modernAppearanceCustomTheme"));
        auto layout = pageLayout(page);

        layout->addWidget(sectionTitle(tr("Style sheet file"), page));
        auto fileRow = new QHBoxLayout();
        fileRow->setSpacing(Metrics::SpaceSm);
        m_styleSheetName = createLabel({}, QStringLiteral("value"), TextStyle::Body, page);
        m_styleSheetName->setObjectName(QStringLiteral("modernStyleSheetName"));
        m_styleSheetName->setProperty("modernField", true);
        fileRow->addWidget(m_styleSheetName, 1);
        auto choose = createButton(tr("Choose…"), QStringLiteral("secondary"), page);
        choose->setObjectName(QStringLiteral("modernChooseStyleSheet"));
        connect(choose, &QPushButton::clicked, this, &AppearanceDialog::chooseStyleSheet);
        fileRow->addWidget(choose);
        m_removeStyleSheet = createButton(tr("Remove"), QStringLiteral("secondary"), page);
        m_removeStyleSheet->setObjectName(QStringLiteral("modernRemoveStyleSheet"));
        connect(m_removeStyleSheet, &QPushButton::clicked, this, [this] {
            m_styleSheetError->hide();
            auto appearance = Appearance::current();
            appearance.customStyleSheet.clear();
            appearance.save();
        });
        fileRow->addWidget(m_removeStyleSheet);
        layout->addLayout(fileRow);

        m_styleSheetError = createLabel({}, QStringLiteral("error"), TextStyle::Caption, page);
        m_styleSheetError->setObjectName(QStringLiteral("modernStyleSheetError"));
        m_styleSheetError->setWordWrap(true);
        m_styleSheetError->hide();
        layout->addWidget(m_styleSheetError);

        layout->addWidget(
            hintLabel(tr("A local Qt style sheet (.qss, up to %1 KB) applied on top of the Modern theme and your "
                         "colors. Color tokens such as @accent@, @content@ or @sidebar@ can be used. Rules that "
                         "would change password masking are ignored.")
                          .arg(Appearance::MaxCustomStyleSheetSize / 1024),
                      page));
        layout->addStretch(1);
        return page;
    }

    AppearanceDialog* AppearanceDialog::open(QWidget* parent)
    {
        auto window = parent ? parent->window() : nullptr;
        auto dialog = new AppearanceDialog(window);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->setWindowModality(Qt::WindowModal);
        dialog->setWindowFlag(Qt::Sheet, true);
        dialog->show();
        return dialog;
    }

    void AppearanceDialog::showPage(Page page)
    {
        const int index = static_cast<int>(page);
        m_pageGroup->button(index)->setChecked(true);
        m_pages->setCurrentIndex(index);
    }

    QButtonGroup* AppearanceDialog::addSegmented(QVBoxLayout* layout,
                                                 const QString& title,
                                                 const QStringList& labels,
                                                 const QString& objectNamePrefix)
    {
        auto parent = layout->parentWidget();
        layout->addWidget(sectionTitle(title, parent));
        auto container = new QWidget(parent);
        container->setObjectName(objectNamePrefix);
        container->setProperty("modernRole", QStringLiteral("segmented"));
        container->setAttribute(Qt::WA_StyledBackground);
        auto row = new QHBoxLayout(container);
        row->setContentsMargins(3, 3, 3, 3);
        row->setSpacing(2);
        auto group = new QButtonGroup(container);
        group->setExclusive(true);
        for (int i = 0; i < labels.size(); ++i) {
            auto button = new QPushButton(labels.at(i), container);
            button->setObjectName(QStringLiteral("%1_%2").arg(objectNamePrefix).arg(i));
            button->setProperty("modernRole", QStringLiteral("segment"));
            button->setCheckable(true);
            button->setFlat(true);
            button->setFont(Theme::font(TextStyle::Body));
            button->setCursor(Qt::PointingHandCursor);
            button->setFocusPolicy(Qt::TabFocus);
            button->setAccessibleName(QStringLiteral("%1: %2").arg(title, labels.at(i)));
            group->addButton(button, i);
            row->addWidget(button, 1);
        }
        layout->addWidget(container);
        layout->addSpacing(Metrics::SpaceSm);
        return group;
    }

    void AppearanceDialog::pickColor(const QString& title,
                                     const QColor& initial,
                                     const std::function<void(const QColor&)>& apply,
                                     const std::function<void()>& restore)
    {
        if (m_colorDialog) {
            m_colorDialog->reject();
        }
        auto dialog = new QColorDialog(initial, this);
        m_colorDialog = dialog;
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->setWindowTitle(title);
        connect(dialog, &QColorDialog::currentColorChanged, this, [this, apply](const QColor& color) {
            m_pendingPreview = [apply, color] { apply(color); };
            m_previewTimer->start();
        });
        connect(dialog, &QColorDialog::colorSelected, this, [this, apply](const QColor& color) {
            m_previewTimer->stop();
            m_pendingPreview = {};
            apply(color);
        });
        connect(dialog, &QDialog::rejected, this, [this, restore] {
            m_previewTimer->stop();
            m_pendingPreview = {};
            restore();
        });
        dialog->open();
    }

    void AppearanceDialog::chooseStyleSheet()
    {
        const auto current = Appearance::current().customStyleSheet;
        const auto start = current.isEmpty() ? QDir::homePath() : QFileInfo(current).absolutePath();
        const auto path =
            QFileDialog::getOpenFileName(this, tr("Choose Style Sheet"), start, tr("Qt style sheets (*.qss)"));
        if (!path.isEmpty()) {
            setCustomStyleSheet(path);
        }
    }

    bool AppearanceDialog::setCustomStyleSheet(const QString& path)
    {
        QString error;
        Appearance::loadCustomStyleSheet(path, &error);
        if (!error.isEmpty()) {
            m_styleSheetError->setText(error);
            m_styleSheetError->show();
            return false;
        }
        m_styleSheetError->hide();
        auto appearance = Appearance::current();
        appearance.customStyleSheet = QFileInfo(path).absoluteFilePath();
        appearance.save();
        return true;
    }

    void AppearanceDialog::setCustomAccent(const QColor& color)
    {
        if (!color.isValid()) {
            return;
        }
        auto appearance = Appearance::current();
        appearance.accent = QColor(color.rgb()).name();
        appearance.save();
    }

    void AppearanceDialog::setPanelColor(ColorRole role, const QColor& color)
    {
        auto appearance = Appearance::current();
        appearance.setPanelColor(role, editsDarkColors(), color);
        appearance.save();
    }

    void AppearanceDialog::applyPalette(const QString& id)
    {
        auto appearance = Appearance::current();
        appearance.applyPalette(id);
        appearance.save();
    }

    void AppearanceDialog::resetToDefaults()
    {
        m_styleSheetError->hide();
        Appearance::defaults().save();
    }

    bool AppearanceDialog::editsDarkColors() const
    {
        // What you see is what you edit
        return appIsDark();
    }

    bool AppearanceDialog::isPreviewingMode() const
    {
        return !m_themeBeforePreview.isEmpty();
    }

    QButtonGroup* AppearanceDialog::modeGroup() const
    {
        return m_modeGroup;
    }

    void AppearanceDialog::setApplicationTheme(const QString& theme)
    {
        // Trigger the existing View > Theme action: its handler stores the setting, applies the theme
        // and keeps the menu's check mark in sync. Fallback without a main window: same two steps.
        static const QHash<QString, QString> actions = {{QStringLiteral("auto"), QStringLiteral("actionThemeAuto")},
                                                        {QStringLiteral("light"), QStringLiteral("actionThemeLight")},
                                                        {QStringLiteral("dark"), QStringLiteral("actionThemeDark")}};
        auto window = parentWidget() ? parentWidget()->window() : nullptr;
        auto action = window ? window->findChild<QAction*>(actions.value(theme)) : nullptr;
        if (config()->get(Config::GUI_ApplicationTheme).toString() == theme) {
            // nothing to change
        } else if (action) {
            action->trigger();
        } else if (kpxcApp) {
            config()->set(Config::GUI_ApplicationTheme, theme);
            kpxcApp->applyTheme();
        }
        syncFromAppearance();
        applyTheme();
    }

    void AppearanceDialog::previewMode(bool dark)
    {
        if (dark == appIsDark()) {
            syncFromAppearance();
            return;
        }
        if (!isPreviewingMode()) {
            m_themeBeforePreview = config()->get(Config::GUI_ApplicationTheme).toString();
            setApplicationTheme(dark ? QStringLiteral("dark") : QStringLiteral("light"));
            return;
        }
        // Back to the original look: end the preview instead of fixing a mode
        endModePreview();
        if (dark != appIsDark()) {
            m_themeBeforePreview = config()->get(Config::GUI_ApplicationTheme).toString();
            setApplicationTheme(dark ? QStringLiteral("dark") : QStringLiteral("light"));
        }
    }

    void AppearanceDialog::endModePreview()
    {
        if (!isPreviewingMode()) {
            return;
        }
        const auto original = m_themeBeforePreview;
        m_themeBeforePreview.clear();
        setApplicationTheme(original);
    }

    void AppearanceDialog::changeEvent(QEvent* event)
    {
        QDialog::changeEvent(event);
        if (event->type() == QEvent::PaletteChange) {
            // System appearance switched while open (Application updates isDarkTheme() after the palette)
            QTimer::singleShot(0, this, [this] {
                syncFromAppearance();
                applyTheme();
            });
        }
    }

    QAbstractButton* AppearanceDialog::accentButton(const QString& id) const
    {
        return m_accentButtons.value(id);
    }

    QAbstractButton* AppearanceDialog::customAccentButton() const
    {
        return m_customAccent;
    }

    QAbstractButton* AppearanceDialog::paletteButton(const QString& id) const
    {
        return m_paletteButtons.value(id);
    }

    QPushButton* AppearanceDialog::colorButton(ColorRole role) const
    {
        return m_colorButtons.value(role);
    }

    QToolButton* AppearanceDialog::colorResetButton(ColorRole role) const
    {
        return m_colorResets.value(role);
    }

    QButtonGroup* AppearanceDialog::densityGroup() const
    {
        return m_densityGroup;
    }

    QButtonGroup* AppearanceDialog::cornersGroup() const
    {
        return m_cornersGroup;
    }

    QButtonGroup* AppearanceDialog::avatarGroup() const
    {
        return m_avatarGroup;
    }

    QButtonGroup* AppearanceDialog::editModeGroup() const
    {
        return m_editModeGroup;
    }

    QCheckBox* AppearanceDialog::secondaryLineCheck() const
    {
        return m_secondaryLine;
    }

    void AppearanceDialog::syncFromAppearance()
    {
        m_syncing = true;
        const auto& appearance = Appearance::current();
        if (appearance.hasCustomAccent()) {
            m_customAccent->setChecked(true);
        } else if (auto button = m_accentButtons.value(Appearance::accentPreset(appearance.accent).id)) {
            button->setChecked(true);
        }
        if (auto button = m_densityGroup->button(static_cast<int>(appearance.density))) {
            button->setChecked(true);
        }
        if (auto button = m_cornersGroup->button(static_cast<int>(appearance.corners))) {
            button->setChecked(true);
        }
        if (auto button = m_avatarGroup->button(static_cast<int>(appearance.avatarStyle))) {
            button->setChecked(true);
        }
        m_secondaryLine->setChecked(appearance.showSecondaryLine);

        const auto palette = appearance.matchingPalette();
        for (auto it = m_paletteButtons.cbegin(); it != m_paletteButtons.cend(); ++it) {
            it.value()->setChecked(it.key() == palette);
        }
        const bool dark = editsDarkColors();
        const auto base = dark ? Theme::dark().colors() : Theme::light().colors();
        for (const auto role : Appearance::colorRoles()) {
            const auto custom = appearance.panelColor(role, dark);
            const QColor shown = custom.isValid()             ? custom
                                 : role == ColorRole::Sidebar ? base.sidebar
                                 : role == ColorRole::Cards   ? base.surface
                                                              : base.content;
            auto chip = m_colorButtons.value(role);
            chip->setText(custom.isValid() ? shown.name().toUpper() : tr("Default"));
            chip->setProperty("modernColor", shown.name());
            m_colorResets.value(role)->setEnabled(custom.isValid());
        }
        if (auto button = m_editModeGroup->button(dark ? 1 : 0)) {
            button->setChecked(true);
        }
        const auto theme = config()->get(Config::GUI_ApplicationTheme).toString();
        const int modeId = theme == QLatin1String("light") ? 1 : theme == QLatin1String("dark") ? 2 : 0;
        if (isPreviewingMode()) {
            m_modeGroup->setExclusive(false);
            for (auto button : m_modeGroup->buttons()) {
                button->setChecked(false);
            }
            m_modeGroup->setExclusive(true);
        } else if (theme != QLatin1String("classic")) {
            m_modeGroup->button(modeId)->setChecked(true);
        }
        // The preview needs a Modern theme; "classic" switches only after a restart
        for (auto button : m_editModeGroup->buttons()) {
            button->setEnabled(theme != QLatin1String("classic") || isPreviewingMode());
        }
        m_colorsHint->setText(
            isPreviewingMode()
                ? tr("Previewing %1 mode. Your usual mode comes back when you close this panel.")
                      .arg(dark ? tr("dark") : tr("light"))
                : tr("Text, borders and highlights adapt to each color automatically so they stay readable. "
                     "Light and dark mode keep their own colors: pick a mode above to edit it."));

        if (appearance.customStyleSheet.isEmpty()) {
            m_styleSheetName->setText(tr("None"));
            m_styleSheetName->setToolTip({});
        } else {
            m_styleSheetName->setText(QFileInfo(appearance.customStyleSheet).fileName());
            m_styleSheetName->setToolTip(QDir::toNativeSeparators(appearance.customStyleSheet));
        }
        m_removeStyleSheet->setEnabled(!appearance.customStyleSheet.isEmpty());
        m_syncing = false;
    }

    void AppearanceDialog::applyTheme()
    {
        const auto theme = Theme::current();
        const auto sheet = theme.styleSheet();
        if (styleSheet() != sheet) {
            setStyleSheet(sheet); // unchanged sheets are not re-applied (avoids restyle loops)
        }
        for (const auto& preset : Appearance::accentPresets()) {
            if (auto button = m_accentButtons.value(preset.id)) {
                button->setIcon(swatchIcon(theme.isDark() ? preset.dark : preset.light, button->isChecked(), theme));
            }
        }
        const auto& appearance = Appearance::current();
        m_customAccent->setIcon(customSwatchIcon(
            appearance.hasCustomAccent() ? QColor(appearance.accent) : QColor(), m_customAccent->isChecked(), theme));
        const bool dark = editsDarkColors();
        for (const auto& preset : Appearance::palettePresets()) {
            if (auto button = m_paletteButtons.value(preset.id)) {
                button->setIcon(palettePreview(preset, dark, button->isChecked(), theme));
            }
        }
        for (auto it = m_colorButtons.cbegin(); it != m_colorButtons.cend(); ++it) {
            it.value()->setIcon(chipIcon(QColor(it.value()->property("modernColor").toString()), theme));
        }
        refreshIcons(this, theme);
    }
} // namespace ModernUI
