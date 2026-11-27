# Modern UI for KeePassXC: guide

An optional, opt-in **Modern** interface for KeePassXC, built with Qt Widgets. The existing interface
(**Classic**) stays the default and is not changed. Modern mode only replaces the presentation; it reuses
KeePassXC's own models, actions, editors and security code paths.

This guide explains how to **build and try** the Modern UI, shows what it looks like, and explains **how
it is wired into KeePassXC** so you can review it, bring it into another branch or extend it.

> All screenshots use a **synthetic** database (`tests/data/ModernUIDemo.kdbx`, password `a`). They are
> off-screen renders made with `QWidget::grab()` by the GUI tests; no real database or desktop capture is
> shown. The yellow banner is the standard "development snapshot" warning of a non-release build.

---

## Contents

1. [Try it in five minutes](#1-try-it-in-five-minutes)
2. [Switching between Classic and Modern](#2-switching-between-classic-and-modern)
3. [Tour](#3-tour)
4. [Customizing the look](#4-customizing-the-look)
5. [How the Modern UI is wired in](#5-how-the-modern-ui-is-wired-in)
6. [Bringing the Modern UI into another branch](#6-bringing-the-modern-ui-into-another-branch)
7. [Security considerations](#7-security-considerations)
8. [Tests and screenshots](#8-tests-and-screenshots)
9. [Known limitations](#9-known-limitations)
10. [Contributing upstream](#10-contributing-upstream)

---

## 1. Try it in five minutes

The Modern UI lives on the branch **`feature/modern-ui`** of
[`manu-rivas/keepassxc`](https://github.com/manu-rivas/keepassxc), based on upstream `develop`.

### Get the code

```sh
git clone https://github.com/manu-rivas/keepassxc.git
cd keepassxc
git switch feature/modern-ui
```

### Build

You need the normal KeePassXC build dependencies (see [`INSTALL.md`](../INSTALL.md)). The Modern UI adds
none. On macOS with Homebrew Qt:

```sh
cmake -S . -B build-modernui -G Ninja \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DCMAKE_PREFIX_PATH=/opt/homebrew/opt/qt \
  -DWITH_GUI_TESTS=ON -DKPXC_FEATURE_DOCS=OFF -DKPXC_FEATURE_NETWORK=OFF
ninja -C build-modernui
```

On Linux, drop `CMAKE_PREFIX_PATH` (or point it at your Qt 6). There are no Modern-specific CMake options:
the Modern code is always compiled in and only activates when selected.

### Run it

Use a throwaway configuration so your real settings are not touched, and open a copy of the demo database
(saving would otherwise rewrite the test fixture):

```sh
mkdir -p /tmp/kpxc-modern && cp tests/data/ModernUIDemo.kdbx /tmp/kpxc-modern/demo.kdbx
build-modernui/src/KeePassXC.app/Contents/MacOS/KeePassXC \
  --config /tmp/kpxc-modern/keepassxc.ini \
  --localconfig /tmp/kpxc-modern/keepassxc-local.ini \
  --ui=modern \
  /tmp/kpxc-modern/demo.kdbx
```

On Linux the binary is `build-modernui/src/keepassxc`. Unlock the demo database with the password **`a`**.

> If you already have KeePassXC running, the new process may hand over to it (single-instance lock). Quit
> your running KeePassXC first, or start the test instance with a private `TMPDIR`
> (`TMPDIR=/tmp/kpxc-modern/tmp ...`), because the lock lives in the temporary directory.

---

## 2. Switching between Classic and Modern

| How | Effect |
|---|---|
| *Settings → General → Interface style*: **Classic** / **Modern (preview)** | Saved in `GUI/InterfaceMode`. KeePassXC offers to restart to apply it |
| `--ui=modern` or `--ui=classic` on the command line | Applies to that launch only; never saved |
| `--ui=<anything else>` | KeePassXC prints an error and exits |
| `--ui=modern-quick` (builds with `-DKPXC_FEATURE_MODERNUI_QUICK=ON` only) | Experimental Qt Quick rendering of the Modern view. See [MODERN_UI_QML.md](MODERN_UI_QML.md) |

**Automatic fallback.** When Modern is selected, a startup guard (`GUI/InterfaceStartupPending`) is armed
before the main window is created. If that startup never completes (for example, a crash), the next launch
falls back to Classic, saves Classic as the preference and shows a warning banner. `--ui=classic` always
bypasses the Modern UI, including any custom style sheet.

Only one interface runs per process. There is never a second unlocked copy of a database.

---

## 3. Tour

### Main window

Three columns: sidebar (database, navigation, groups, tags and saved searches), entry list and entry
details.

| Light | Dark |
|---|---|
| ![Main window, light](screenshots/modern-light.png) | ![Main window, dark](screenshots/modern-dark.png) |

- **Sidebar.** Database name with a lock button, "All Entries" and "Database Reports". Upstream's
  `GroupView` and `TagView` are reparented here with a line-icon delegate. The footer has Database Settings,
  **Appearance** and Settings.
- **Entry list.** Avatar tiles show the entry's initial (or its custom icon) and an expiry badge. Hover
  buttons copy the username or password through KeePassXC's own copy actions, so clipboard clearing still
  applies.
- **Details.** Cards for username, password (masked, explicit reveal), TOTP, website, custom fields, tags,
  dates and attachments. Tooltips show keyboard shortcuts, never secret values.
- **Top bar.** The existing toolbar, restyled: a centered search field, "New Entry" and lock. Actions removed
  from the toolbar stay in the menus.

### Entry editor

Everyday fields are edited in place in the details column: title, username, password (upstream's
`PasswordWidget`, with generator and strength meter), website, tags, expiry and notes. **"More options…"**
opens the full upstream editor for attachments, attributes, auto-type, browser settings and history.

| Light | Dark |
|---|---|
| ![Entry editor, light](screenshots/modern-editor-light.png) | ![Entry editor, dark](screenshots/modern-editor-dark.png) |

### Unlock screen

Upstream's `DatabaseOpenWidget`, restyled only. The authentication logic is untouched.

![Unlock screen](screenshots/modern-unlock.png)

### Other pages

The full entry editor, entry history, group editor, reports and database settings get the Modern style
sheet. Their logic, validation and saving are upstream's. Modal dialogs (application settings, password
generator, database wizard, import/export) keep the standard style.

---

## 4. Customizing the look

Open **Appearance** from the bottom of the sidebar. Every change applies immediately and is saved in the
`GUI/Modern*` configuration keys.

| General | Colors |
|---|---|
| ![Appearance, General tab](screenshots/modern-appearance.png) | ![Appearance, Colors tab](screenshots/modern-appearance-colors.png) |

| Setting | Options |
|---|---|
| Mode | Automatic / Light / Dark (the same as *View → Theme*) |
| Accent | 8 presets, or any color (adjusted automatically for contrast) |
| Density | Compact / Comfortable / Spacious |
| Corners | Square / Rounded / Extra round |
| Entry icons | Initials, or the database's original icons |
| Secondary line | Show or hide the username/website under the title |
| Area colors | Background of the top bar, sidebar, entry list, details and cards, separately for light and dark |
| Palettes | Default, Sand, Mist, Dark sidebar, Forest |
| Custom theme | A local `.qss` file (≤ 256 KB) added on top of the Modern sheet; it can use the color tokens |
| Theme files | *Import Theme…* / *Export Theme…*: share all of the above (except the `.qss`) as a `.kpxctheme` file |

Only backgrounds are chosen by the user. For each customized area, text, border, hover, selection, status
and accent colors are derived from the background and adjusted until they reach WCAG contrast (≥ 4.5:1).
In the Colors tab, choosing the other mode previews it; your theme setting is restored when the panel
closes.

Theme files (`.kpxctheme`) are small JSON files with colors and layout settings only (≤ 64 KiB, `#rrggbb`
colors, fixed option names). They never contain database data or a style sheet, and nothing in them is
executed. In the experimental Qt Quick mode, *Appearance* opens a page with a live preview, theme cards,
a palette generator and a contrast report. See [MODERN_UI_QML.md](MODERN_UI_QML.md#theme-editor-and-theme-files).

### Examples

| Dark sidebar palette (light mode) | Sand palette (light mode) |
|---|---|
| ![Dark sidebar palette](screenshots/modern-palette-contrast-light.png) | ![Sand palette](screenshots/modern-palette-sand-light.png) |

| Mist palette (light mode) | Violet accent, compact density, original icons (dark mode) |
|---|---|
| ![Mist palette](screenshots/modern-palette-mist-light.png) | ![Violet, compact, original icons](screenshots/modern-violet-compact.png) |

| Dark sidebar (dark mode) | Sand (dark mode) |
|---|---|
| ![Dark sidebar palette, dark](screenshots/modern-palette-contrast-dark.png) | ![Sand palette, dark](screenshots/modern-palette-sand-dark.png) |

| Mist (dark mode) | Blue accent |
|---|---|
| ![Mist palette, dark](screenshots/modern-palette-mist-dark.png) | ![Blue accent](screenshots/modern-blue.png) |

---

## 5. How the Modern UI is wired in

### The idea

There is **one** `MainWindow` and **one** `DatabaseWidget` per open database, exactly as in Classic. In
Modern mode, new views are placed on top of the same widgets:

- The Modern entry list uses the hidden `EntryView`'s **model and selection model**, so
  `currentSelectedEntry()`, copy, delete, clone and every shortcut keep working unchanged.
- `GroupView` and `TagView` are reparented into the Modern sidebar.
- Toolbar `QAction`s are reused, not duplicated.
- The Modern style sheet is set only on Modern widgets, never application-wide.

Locking, auto-type, browser integration, inactivity timers and clipboard handling therefore keep a single
code path.

### Startup flow

```
main.cpp
 ├─ parse --ui                         ─► reject invalid values
 ├─ ModernUI::resolveStartupMode()     ─► Classic or Modern for this process (arms the guard)
 ├─ MainWindow()
 │   ├─ applySettingsChanges()         ─► MainWindowChrome::apply()      (Modern only: toolbar, tabs)
 │   └─ DatabaseWidget()  (per database)
 │       └─ end of constructor         ─► DatabaseView::install()        (Modern only: 3-column view)
 └─ ModernUI::markStartupComplete()    ─► disarms the guard; shows the recovery banner if needed
```

### New code: `src/gui-modernui/`

```
src/gui-modernui/
├── modernui.cmake             Source list, included from src/CMakeLists.txt
├── InterfaceMode.*            Classic/Modern selection, --ui override, startup guard
├── InterfaceModeComboBox.*    The "Interface style" selector in Settings
├── theme/
│   ├── Theme.*                Design tokens (light/dark), fonts, QSS token resolution, per-area themes
│   └── Appearance.*           Customization model (Config-backed) + change notifier
├── components/                Buttons, avatars, icons, field rows, list and sidebar delegates
├── views/                     DatabaseView, Sidebar, EntryListPanel, EntryDetailsPanel,
│                              EntryEditorPanel, MainWindowChrome, AppearanceDialog
└── resources/                 modern.qss template, 27 original SVG line icons, modernui.qrc
```

### Hooks in existing files

The rest of KeePassXC only sees a few small hooks: **101 added lines in 10 files**, no lines removed or
reformatted, and no `.ui` file changed. Each code hook is marked with a `// Modern UI:` comment.

| File | Hook |
|---|---|
| `src/CMakeLists.txt` | `include(gui-modernui/modernui.cmake)` after `gui_SOURCES` |
| `src/main.cpp` | `--ui` option and validation; `resolveStartupMode()` before `MainWindow`; `markStartupComplete()` and the recovery banner after it |
| `src/gui/MainWindow.cpp` | End of `applySettingsChanges()`: `MainWindowChrome::apply()` in Modern mode |
| `src/gui/DatabaseWidget.cpp` | End of the constructor: `DatabaseView::install()` in Modern mode |
| `src/gui/ApplicationSettingsWidget.{h,cpp}` | "Interface style" row, load/save and restart prompt |
| `src/core/Config.{h,cpp}` | `GUI/InterfaceMode` (roaming), `GUI/InterfaceStartupPending` and `GUI/ModernSplitterState` (local), and the `GUI/Modern*` appearance keys (roaming, except the custom style sheet path, which is local) |
| `tests/CMakeLists.txt`, `tests/gui/CMakeLists.txt` | `testinterfacemode` and `testguimodernui` targets |

The two view hooks look like this:

```cpp
// src/gui/DatabaseWidget.cpp, end of the constructor
// Modern UI: present the view page with the Modern three-column layout
if (ModernUI::isModern(ModernUI::currentMode())) {
    ModernUI::DatabaseView::install(this, hbox, m_mainSplitter, m_groupView, m_tagView, m_entryView);
}

// src/gui/MainWindow.cpp, end of applySettingsChanges()
// Modern UI: Modern toolbar and tab bar presentation
if (ModernUI::isModern(ModernUI::currentMode())) {
    ModernUI::MainWindowChrome::apply(m_ui->toolBar, m_ui->tabWidget);
}
```

In Classic mode these conditions are false, so no Modern view code runs. (`isModern()` is true for `modern`
and for the experimental `modern-quick` mode.)

### Extending it

- **New view or widget:** add the files under `src/gui-modernui/` and list the `.cpp` in
  `src/gui-modernui/modernui.cmake`.
- **New icon:** add an SVG to `src/gui-modernui/resources/icons/` and register it in `modernui.qrc`.
- **New colors or style rules:** add a token in `theme/Theme.*` and use it as `@token@` in
  `resources/modern.qss`.
- **New setting:** add a `GUI_Modern*` key in `src/core/Config.{h,cpp}` and expose it through
  `theme/Appearance.*`, which notifies the views so they restyle live.
- Strings must use `tr()`. Run `release-tool.py i18n lupdate` to update `share/translations/`.

---

## 6. Bringing the Modern UI into another branch

The work is three commits on top of `develop` `cd422365`:

| Commit | Content |
|---|---|
| `e8c7245e` Add Classic/Modern interface selection | `InterfaceMode`, the settings selector, `--ui`, the startup guard, Config keys, `testinterfacemode` |
| `14ad5ef1` Add optional Modern UI presentation layer | `src/gui-modernui/` (theme, components, views, resources), the two view hooks, `testguimodernui`, the demo database |
| `59990452` Update translation sources | `share/translations/keepassxc_en.ts`: 163 new source texts, none removed |

To bring it into your own branch based on a recent `develop`:

```sh
git remote add modern https://github.com/manu-rivas/keepassxc.git
git fetch modern feature/modern-ui
git switch -c my-branch origin/develop          # or your own base
git cherry-pick e8c7245e 14ad5ef1               # code
git cherry-pick 59990452                        # or regenerate: release-tool.py i18n lupdate
```

Conflicts, if any, are limited to the hook lines listed in [section 5](#hooks-in-existing-files). Because
all hooks are additions, resolving them means keeping both sides. Afterwards, rebuild and run
`testinterfacemode` and `testguimodernui` (see [section 8](#8-tests-and-screenshots)).

To remove the Modern UI, revert the commits, or delete `src/gui-modernui/` and the hook lines.

---

## 7. Security considerations

| Area | How it is preserved |
|---|---|
| Protected components | Not modified: crypto, KDF, KDBX, database authentication, secure memory, YubiKey, browser protocol, password generator, TOTP, passkeys. Nothing under `src/crypto`, `src/format`, `src/keys`, `src/browser`, `src/fdosecrets`, `src/sshagent` or `src/quickunlock` is touched |
| Password masking | Masked by default with an explicit reveal. The revealed value is cleared on selection change and on lock (tested). Secrets never appear in tooltips, accessible names or object names (tested) |
| Clipboard | The copy buttons call the existing `DatabaseWidget` slots, so clipboard clearing applies |
| Locking | Lock is never blocked. On lock, the Modern field rows and editor are destroyed, so no secret stays in a widget (tested) |
| Entry writes | The same `Entry` setters and `beginUpdate()`/`endUpdate()` as `EditEntryWidget`, so history is kept |
| Upstream editor | When an edit is redirected to the Modern editor, `EditEntryWidget::clear()` runs first |
| Unlock screen | Upstream `DatabaseOpenWidget`, styling only |
| Custom style sheet | A local file chosen by the user, at most 256 KB, with its path stored in the local config. `lineedit-password-mask-delay` is stripped, so a theme cannot reveal typed characters. QSS cannot run code or fetch from the network. Residual risk: a sheet from an untrusted source could hide or restyle elements. Mitigations: "Remove" and "Reset to Defaults" in the panel, and `--ui=classic` |
| Offline | No network access. Icons and style sheets are compiled into the binary |

---

## 8. Tests and screenshots

### Running the tests

```sh
(cd build-modernui && ctest --output-on-failure)
./build-modernui/tests/testinterfacemode
./build-modernui/tests/gui/testguimodernui
```

### Regenerating the screenshots

The GUI test can write its off-screen renders to a directory:

```sh
KPXC_MODERNUI_SCREENSHOT_DIR=/tmp/shots ./build-modernui/tests/gui/testguimodernui
```

The demo database is generated from `tests/data/ModernUIDemo.py` (all data is fake).

### Results

Measured on macOS 27.2.1 (arm64), AppleClang 21, Qt 6.12.0, `RelWithDebInfo`, with
`-DWITH_GUI_TESTS=ON -DKPXC_FEATURE_NETWORK=OFF`, on `develop` `cd422365` plus these commits:

| Suite | Result |
|---|---|
| `testguimodernui` (new, 27 test cases) | All pass (the screenshot step is skipped unless `KPXC_MODERNUI_SCREENSHOT_DIR` is set) |
| `testinterfacemode` (new, 10 test cases) | All pass |
| All other `ctest` suites except `testgui` and `testguibrowser` (including `testpasskeys`) | All pass |
| `testgui`, `testguibrowser` | Failures only on `hasFocus()` checks while the desktop was in use. Not yet compared with unmodified `develop` on an idle desktop. These suites run in Classic mode, where no Modern view code runs |

`testguimodernui` covers view installation and shared selection; masking, reveal and absence of secrets in
tooltips and accessible text; clearing on lock; the Modern editor (redirect, save with history, create,
close on lock, "More options"); toolbar idempotency; splitter persistence; appearance persistence and live
restyle; accent and area-color contrast; custom `.qss` handling; and light/dark switching.

**Not tested yet:** Linux and Windows, screen readers (VoiceOver and others), YubiKey, and a full
`testgui`/`testguibrowser` run on an idle desktop.

---

## 9. Known limitations

- **Unsaved Modern editor drafts are discarded on lock.** Upstream's editor asks "Discard changes and lock?".
  The Modern editor cannot block a lock without an upstream change, so the draft is discarded and never
  written.
- **The Modern editor covers the everyday fields.** Everything else goes through "More options…".
- **Modal dialogs keep the standard style.**
- **The unlock screen is styled, not rebuilt,** on purpose, because it is the authentication flow.
- **Forcing Light while macOS is in dark mode leaves the native title bar and menus dark.** This is existing
  upstream behavior.
- **Qt Quick:** an experimental Qt Quick rendering of the main view, the entry editor and an Appearance page
  exists on `feature/modern-ui-qml`. [MODERN_UI_QML.md](MODERN_UI_QML.md) has the migration plan.

---

## 10. Contributing upstream

This guide and `docs/screenshots/` are in their own commit so they can be dropped from the branch before a
pull request. Upstream would get the content in the PR description, with the screenshots as attachments.

Following [`.github/CONTRIBUTING.md`](../.github/CONTRIBUTING.md):

- **Discuss first.** Open a feature-request issue (or ask in Matrix `#keepassxc-dev`) with this guide and the
  screenshots, to agree on scope and on how to split the work.
- **Possible split:** (1) interface selection, (2) design system and main view, (3) Modern entry editor,
  (4) appearance customization.
- **Disclose AI use.** Most of this work was written with Claude Code (Anthropic), model Claude Opus 5.5, and
  the PR must say so.
- **Before the PR:** test on Linux and Windows, and compare `testgui`/`testguibrowser` with unmodified
  `develop` on an idle desktop.
