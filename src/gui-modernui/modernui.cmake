# Modern UI: optional presentation layer (Settings > General > Interface style).
# Included from src/CMakeLists.txt; paths are relative to src/.

list(APPEND gui_SOURCES
        gui-modernui/InterfaceMode.cpp
        gui-modernui/InterfaceModeComboBox.cpp
        gui-modernui/theme/Appearance.cpp
        gui-modernui/theme/Theme.cpp
        gui-modernui/theme/ThemeFiles.cpp
        gui-modernui/components/CategoryListDelegate.cpp
        gui-modernui/components/Components.cpp
        gui-modernui/components/CopyToast.cpp
        gui-modernui/components/EntryListDelegate.cpp
        gui-modernui/components/FieldRow.cpp
        gui-modernui/components/SidebarItemDelegate.cpp
        gui-modernui/components/TotpRing.cpp
        gui-modernui/views/AppearanceDialog.cpp
        gui-modernui/views/DatabaseView.cpp
        gui-modernui/views/EntryDetailsPanel.cpp
        gui-modernui/views/EntryEditorPanel.cpp
        gui-modernui/views/EntryListPanel.cpp
        gui-modernui/views/MainWindowChrome.cpp
        gui-modernui/views/Sidebar.cpp
        gui-modernui/resources/modernui.qrc)

# Experimental Qt Quick renderer (option KPXC_FEATURE_MODERNUI_QUICK). Linked through modernui_LIBRARIES.
set(modernui_LIBRARIES "")
if(KPXC_FEATURE_MODERNUI_QUICK)
    list(APPEND gui_SOURCES
            gui-modernui/quick/QuickBridge.cpp
            gui-modernui/quick/QuickDatabaseView.cpp
            gui-modernui/quick/QuickEntryEditor.cpp
            gui-modernui/quick/QuickEntryModel.cpp
            gui-modernui/quick/QuickGroupEditor.cpp
            gui-modernui/quick/QuickIconLibrary.cpp
            gui-modernui/quick/QuickPasswordGenerator.cpp
            gui-modernui/quick/QuickReports.cpp
            gui-modernui/quick/QuickDatabaseSecurity.cpp
            gui-modernui/quick/QuickDatabaseSettings.cpp
            gui-modernui/quick/QuickSettings.cpp
            gui-modernui/quick/QuickContextMenu.cpp
            gui-modernui/quick/QuickPanel.cpp
            gui-modernui/quick/QuickTopBar.cpp
            gui-modernui/quick/QuickImageProvider.cpp
            gui-modernui/quick/QuickTheme.cpp
            gui-modernui/quick/QuickThemeEditor.cpp
            gui-modernui/quick/SecretText.cpp
            gui-modernui/quick/qml/modernquick.qrc)
    set(modernui_LIBRARIES Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::QuickWidgets)
endif()
