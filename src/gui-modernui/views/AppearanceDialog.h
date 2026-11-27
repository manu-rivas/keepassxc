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

#ifndef KEEPASSXC_MODERNUI_APPEARANCEDIALOG_H
#define KEEPASSXC_MODERNUI_APPEARANCEDIALOG_H

#include <QDialog>
#include <QHash>
#include <QPointer>
#include <functional>

#include "gui-modernui/theme/Appearance.h"

class QAbstractButton;
class QButtonGroup;
class QCheckBox;
class QColorDialog;
class QLabel;
class QPushButton;
class QStackedWidget;
class QTimer;
class QToolButton;
class QVBoxLayout;

namespace ModernUI
{
    /**
     * Modern UI "Appearance" panel, in three tabs:
     *  - General: accent (presets or any color), density, corners, entry icons, secondary line
     *  - Colors: ready-made palettes and a background color per area (top bar, sidebar, list,
     *    details, cards), stored separately for light and dark mode
     *  - Custom theme: optional local .qss file
     * Presentation only; every change is saved immediately and previewed live behind the sheet.
     */
    class AppearanceDialog : public QDialog
    {
        Q_OBJECT

    public:
        explicit AppearanceDialog(QWidget* parent = nullptr);

        /// Opens the panel as a window-modal sheet over the given window.
        static AppearanceDialog* open(QWidget* parent);

        enum class Page
        {
            General,
            Colors,
            CustomTheme
        };
        void showPage(Page page);

        QAbstractButton* accentButton(const QString& id) const;
        QAbstractButton* customAccentButton() const;
        QAbstractButton* paletteButton(const QString& id) const;
        QPushButton* colorButton(ColorRole role) const;
        QToolButton* colorResetButton(ColorRole role) const;
        QButtonGroup* densityGroup() const;
        QButtonGroup* cornersGroup() const;
        QButtonGroup* avatarGroup() const;
        QButtonGroup* editModeGroup() const;
        /// General tab: Automatic / Light / Dark (the application theme, same as View > Theme).
        QButtonGroup* modeGroup() const;
        /// True while the Colors tab shows the other mode; closing the panel restores the user's theme.
        bool isPreviewingMode() const;
        QCheckBox* secondaryLineCheck() const;

        /// Which mode the Colors tab edits (defaults to the current appearance).
        bool editsDarkColors() const;
        void setCustomAccent(const QColor& color);
        void setPanelColor(ColorRole role, const QColor& color);
        void applyPalette(const QString& id);
        /// Validates and applies a local style sheet; returns false and shows the error otherwise.
        bool setCustomStyleSheet(const QString& path);
        void resetToDefaults();

    protected:
        void changeEvent(QEvent* event) override;

    private:
        void setApplicationTheme(const QString& theme);
        void previewMode(bool dark);
        void endModePreview();
        QWidget* buildGeneralPage();
        QWidget* buildColorsPage();
        QWidget* buildCustomThemePage();
        QButtonGroup* addSegmented(QVBoxLayout* layout,
                                   const QString& title,
                                   const QStringList& labels,
                                   const QString& objectNamePrefix);
        void pickColor(const QString& title,
                       const QColor& initial,
                       const std::function<void(const QColor&)>& apply,
                       const std::function<void()>& restore);
        void chooseStyleSheet();
        void syncFromAppearance();
        void applyTheme();

        QStackedWidget* m_pages = nullptr;
        QButtonGroup* m_pageGroup = nullptr;
        QHash<QString, QAbstractButton*> m_accentButtons;
        QToolButton* m_customAccent = nullptr;
        QButtonGroup* m_accentGroup = nullptr;
        QHash<QString, QAbstractButton*> m_paletteButtons;
        QButtonGroup* m_paletteGroup = nullptr;
        QHash<ColorRole, QPushButton*> m_colorButtons;
        QHash<ColorRole, QToolButton*> m_colorResets;
        QButtonGroup* m_editModeGroup = nullptr;
        QButtonGroup* m_modeGroup = nullptr;
        QString m_themeBeforePreview;
        QLabel* m_colorsHint = nullptr;
        QButtonGroup* m_densityGroup = nullptr;
        QButtonGroup* m_cornersGroup = nullptr;
        QButtonGroup* m_avatarGroup = nullptr;
        QCheckBox* m_secondaryLine = nullptr;
        QLabel* m_styleSheetName = nullptr;
        QLabel* m_styleSheetError = nullptr;
        QPushButton* m_removeStyleSheet = nullptr;
        QPointer<QColorDialog> m_colorDialog;
        QTimer* m_previewTimer = nullptr;
        std::function<void()> m_pendingPreview;
        bool m_syncing = false;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_APPEARANCEDIALOG_H
