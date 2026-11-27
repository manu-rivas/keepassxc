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

#ifndef KEEPASSXC_MODERNUI_QUICKTHEMEEDITOR_H
#define KEEPASSXC_MODERNUI_QUICKTHEMEEDITOR_H

#include <QColor>
#include <QDialog>
#include <QPointer>
#include <QVariantList>

class QQmlContext;
class QQuickItem;
class QQuickWidget;

namespace ModernUI
{
    class Appearance;

    /**
     * Model of the Qt Quick theme editor (context property "themeEditor").
     *
     * Every change is applied and saved immediately through Appearance (the same settings as the Appearance
     * panel), so the whole window is the preview. Light and dark colors are edited separately; editing the
     * other mode temporarily switches the application to it and is restored when the editor closes.
     * Theme files are data-only and go through Appearance::fromThemeFile()/toThemeFile().
     */
    class QuickThemeEditor : public QObject
    {
        Q_OBJECT
        Q_PROPERTY(QVariantList accentPresets READ accentPresets NOTIFY changed)
        Q_PROPERTY(QVariantList palettePresets READ palettePresets NOTIFY changed)
        Q_PROPERTY(QVariantList areas READ areas NOTIFY changed)
        Q_PROPERTY(QVariantList contrast READ contrast NOTIFY changed)
        Q_PROPERTY(QString accent READ accent NOTIFY changed)
        Q_PROPERTY(QColor accentColor READ accentColor NOTIFY changed)
        Q_PROPERTY(bool customAccent READ customAccent NOTIFY changed)
        Q_PROPERTY(QString palette READ palette NOTIFY changed)
        Q_PROPERTY(QString density READ density NOTIFY changed)
        Q_PROPERTY(QString corners READ corners NOTIFY changed)
        Q_PROPERTY(QString avatarStyle READ avatarStyle NOTIFY changed)
        Q_PROPERTY(bool secondaryLine READ secondaryLine NOTIFY changed)
        Q_PROPERTY(bool editingDark READ editingDark NOTIFY changed)
        Q_PROPERTY(QString themeName READ themeName WRITE setThemeName NOTIFY themeNameChanged)
        Q_PROPERTY(QString message READ message NOTIFY messageChanged)

    public:
        explicit QuickThemeEditor(QWidget* dialog, QObject* parent = nullptr);
        ~QuickThemeEditor() override;

        QVariantList accentPresets() const;
        QVariantList palettePresets() const;
        QVariantList areas() const;
        QVariantList contrast() const;
        QString accent() const;
        QColor accentColor() const;
        bool customAccent() const;
        QString palette() const;
        QString density() const;
        QString corners() const;
        QString avatarStyle() const;
        bool secondaryLine() const;
        bool editingDark() const;
        QString themeName() const;
        void setThemeName(const QString& name);
        QString message() const;

        Q_INVOKABLE void setAccent(const QString& id);
        Q_INVOKABLE void setCustomAccent(const QColor& color);
        Q_INVOKABLE void applyPalette(const QString& id);
        Q_INVOKABLE void generate(const QColor& tint, qreal intensity);
        Q_INVOKABLE void setAreaColor(const QString& area, const QColor& color);
        Q_INVOKABLE void resetArea(const QString& area);
        Q_INVOKABLE void setDensity(const QString& density);
        Q_INVOKABLE void setCorners(const QString& corners);
        Q_INVOKABLE void setAvatarStyle(const QString& style);
        Q_INVOKABLE void setSecondaryLine(bool show);
        Q_INVOKABLE void setEditingDark(bool dark);
        // Native color dialog; returns an invalid color when cancelled
        Q_INVOKABLE QColor pickColor(const QColor& initial, const QString& title);
        Q_INVOKABLE void importTheme();
        Q_INVOKABLE void exportTheme();
        Q_INVOKABLE void resetToDefaults();
        Q_INVOKABLE void openAdvanced();
        Q_INVOKABLE void close();

        // Restores the application mode if the editor switched it for previewing
        void endModePreview();

    signals:
        void changed();
        void themeNameChanged();
        void messageChanged();
        void closeRequested();

    private:
        bool appIsDark() const;
        void setApplicationTheme(const QString& theme);
        void setMessage(const QString& message);
        template <typename F> void update(F&& change);

        QPointer<QWidget> m_dialog;
        QString m_themeName;
        QString m_message;
        QString m_themeBeforePreview;
    };

    /**
     * Window hosting the Qt Quick theme editor (ThemeEditor.qml) on the shared QML engine.
     */
    class QuickThemeEditorDialog : public QDialog
    {
        Q_OBJECT

    public:
        explicit QuickThemeEditorDialog(QWidget* parent = nullptr);
        ~QuickThemeEditorDialog() override;

        static QuickThemeEditorDialog* open(QWidget* parent);

        bool isReady() const;
        QuickThemeEditor* editor() const;
        QQuickItem* rootItem() const;
        QQuickWidget* quickWidget() const;

    protected:
        bool eventFilter(QObject* watched, QEvent* event) override;
        void done(int result) override;

    private:
        QQuickWidget* m_quick;
        QuickThemeEditor* m_editor;
        QQmlContext* m_context;
        QPointer<QQuickItem> m_root;
    };
} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_QUICKTHEMEEDITOR_H
