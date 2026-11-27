# Modern UI: optional presentation layer (Settings > General > Interface style).
# Included from src/CMakeLists.txt; paths are relative to src/.

list(APPEND gui_SOURCES
        gui-modernui/InterfaceMode.cpp
        gui-modernui/InterfaceModeComboBox.cpp
        gui-modernui/theme/Appearance.cpp
        gui-modernui/theme/Theme.cpp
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
