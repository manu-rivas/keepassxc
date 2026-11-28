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
#include <QPointer>
#include <QVariantList>

class QWidget;

class Database;
class DatabaseWidget;

namespace ModernUI
{
    class Appearance;

    /**
     * Appearance page of the Qt Quick renderer (QuickBridge::appearance, page "appearance").
     *
     * Every change is applied and saved immediately through Appearance (the same settings as the Appearance
     * panel), so the whole window is the preview. mode is the application theme (View > Theme: "auto",
     * "light", "dark"); area colors are edited for the mode in use. Theme files are data-only and go through
     * Appearance::fromThemeFile()/toThemeFile().
     * palettePresets: [{id, name, swatches: [sidebar, list, details, cards]}] for the mode in use.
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
        Q_PROPERTY(QString tagStyle READ tagStyle NOTIFY changed)
        Q_PROPERTY(QString tagTint READ tagTint NOTIFY changed)
        Q_PROPERTY(bool editingDark READ editingDark NOTIFY changed)
        Q_PROPERTY(QString mode READ mode NOTIFY changed)
        Q_PROPERTY(QString themeName READ themeName WRITE setThemeName NOTIFY themeNameChanged)
        Q_PROPERTY(QString message READ message NOTIFY messageChanged)
        // Editing the style of this database only, instead of the appearance of the application
        Q_PROPERTY(bool databaseScope READ databaseScope WRITE setDatabaseScope NOTIFY changed)
        Q_PROPERTY(bool databaseAvailable READ databaseAvailable NOTIFY changed)
        Q_PROPERTY(bool databaseHasStyle READ databaseHasStyle NOTIFY changed)

    public:
        // host: parent of the color and file dialogs; its window holds the View > Theme actions
        explicit QuickThemeEditor(QWidget* host, QObject* parent = nullptr);

        bool databaseScope() const;
        void setDatabaseScope(bool scope);
        bool databaseAvailable() const;
        bool databaseHasStyle() const;
        // Back to the appearance of the application for this database
        Q_INVOKABLE void removeDatabaseStyle();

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
        QString tagStyle() const;
        QString tagTint() const;
        bool editingDark() const;
        QString mode() const;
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
        Q_INVOKABLE void setTagStyle(const QString& style);
        Q_INVOKABLE void setTagTint(const QString& tint);
        Q_INVOKABLE void setMode(const QString& mode);
        // Native color dialog; returns an invalid color when cancelled
        Q_INVOKABLE QColor pickColor(const QColor& initial, const QString& title);
        Q_INVOKABLE void importTheme();
        Q_INVOKABLE void exportTheme();
        Q_INVOKABLE void resetToDefaults();
        Q_INVOKABLE void close();

    signals:
        void changed();
        void themeNameChanged();
        void messageChanged();
        void closeRequested();

    private:
        bool appIsDark() const;
        QSharedPointer<Database> database() const;
        Appearance working() const;
        QPointer<DatabaseWidget> m_dbWidget;
        bool m_databaseScope = false;
        void setMessage(const QString& message);
        template <typename F> void update(F&& change);

        QPointer<QWidget> m_host;
        // A light/dark choice already shown by the scene and not yet applied to the application
        QString m_pendingMode;
        QString m_themeName;
        QString m_message;
    };

} // namespace ModernUI

#endif // KEEPASSXC_MODERNUI_QUICKTHEMEEDITOR_H
