# Modern UI: optional Qt Quick interface (Settings > General > Interface style).
# Included from src/CMakeLists.txt; paths are relative to src/.

# Interface selection is always built: it parses --ui and the stored preference (Classic only when the
# Modern UI is not built in).
list(APPEND gui_SOURCES
        gui-modernui/InterfaceMode.cpp
        gui-modernui/InterfaceModeComboBox.cpp)

# The Modern UI itself (option KPXC_FEATURE_MODERNUI). Linked through modernui_LIBRARIES.
set(modernui_LIBRARIES "")
if(KPXC_FEATURE_MODERNUI)
    list(APPEND gui_SOURCES
            gui-modernui/theme/Appearance.cpp
            gui-modernui/theme/Theme.cpp
            gui-modernui/theme/ThemeFiles.cpp
            gui-modernui/components/CategoryListDelegate.cpp
            gui-modernui/components/Components.cpp
            gui-modernui/views/DatabaseView.cpp
            gui-modernui/views/MainWindowChrome.cpp
            gui-modernui/resources/modernui.qrc
            gui-modernui/quick/QuickBridge.cpp
            gui-modernui/quick/QuickDatabaseStyle.cpp
            gui-modernui/quick/QuickDatabaseView.cpp
            gui-modernui/quick/QuickDisplayText.cpp
            gui-modernui/quick/QuickEntryEditor.cpp
            gui-modernui/quick/QuickEntryModel.cpp
            gui-modernui/quick/QuickGroupEditor.cpp
            gui-modernui/quick/QuickGroupListModel.cpp
            gui-modernui/quick/QuickIconLibrary.cpp
            gui-modernui/quick/QuickPasswordGenerator.cpp
            gui-modernui/quick/QuickReports.cpp
            gui-modernui/quick/QuickDatabaseSecurity.cpp
            gui-modernui/quick/QuickDatabaseSettings.cpp
            gui-modernui/quick/QuickSettings.cpp
            gui-modernui/quick/QuickStartScreen.cpp
            gui-modernui/quick/QuickNewDatabase.cpp
            gui-modernui/quick/QuickContextMenu.cpp
            gui-modernui/quick/QuickPanel.cpp
            gui-modernui/quick/QuickTopBar.cpp
            gui-modernui/quick/QuickUnlockScreen.cpp
            gui-modernui/quick/QuickImageProvider.cpp
            gui-modernui/quick/QuickInputGuard.cpp
            gui-modernui/quick/QuickMessageBox.cpp
            gui-modernui/quick/QuickSession.cpp
            gui-modernui/quick/QuickTheme.cpp
            gui-modernui/quick/SecretInput.cpp
            gui-modernui/quick/QuickThemeEditor.cpp
            gui-modernui/quick/SecretText.cpp
            gui-modernui/quick/qml/modernquick.qrc)
    if(APPLE)
        # The title text of the main window is hidden natively when the view reaches under the title bar
        list(APPEND gui_SOURCES gui-modernui/quick/QuickMacWindow.mm)
    endif()
    set(modernui_LIBRARIES Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::QuickWidgets)
endif()
