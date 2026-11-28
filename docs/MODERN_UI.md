# Modern UI for KeePassXC: guide

An optional **Modern** interface for KeePassXC, built with **Qt Quick / QML**. The existing interface
(**Classic**) stays the default and is not changed. Modern mode only replaces the presentation: it reuses
KeePassXC's own `Database`, `DatabaseWidget`, models, actions and security code paths, and QML only presents
and *requests*.

KeePassXC developers have said they would like to move away from Qt Widgets and the theming problems that
come with it (QSS precedence, palette and style interactions, per-platform style quirks). The Modern UI is a
step-by-step move to Qt Quick that does not risk KeePassXC's security properties.

> All screenshots use a **synthetic** database (`tests/data/ModernUIDemo.kdbx`, password `a`). They are
> off-screen renders made with `QWidget::grab()` by the GUI tests; no real database or desktop capture is
> shown.

| Light | Dark |
|---|---|
| ![Main view, light](screenshots/quick-light.png) | ![Main view, dark](screenshots/quick-dark.png) |

![Copy feedback](screenshots/quick-toast-dark.png)

**Entry editor** (1Password / Proton Pass style, in the details column):

| Light | Dark |
|---|---|
| ![Entry editor, light](screenshots/quick-editor-light.png) | ![Entry editor, dark](screenshots/quick-editor-dark.png) |

**Group editor**:

| Light | Dark |
|---|---|
| ![Group editor, light](screenshots/quick-group-editor-light.png) | ![Group editor, dark](screenshots/quick-group-editor-dark.png) |

**Entry editor, advanced sections** (one-time password, passkey, SSH agent):

| Light | Dark |
|---|---|
| ![Editor advanced sections, light](screenshots/quick-editor-advanced-light.png) | ![Editor advanced sections, dark](screenshots/quick-editor-advanced-dark.png) |

**Context menu** (mirror of the standard entry menu; the same actions and submenus):

| Light, tags submenu | Dark |
|---|---|
| ![Context menu with tags submenu](screenshots/quick-menu-tags-light.png) | ![Context menu, dark](screenshots/quick-menu-dark.png) |

**Password generator** (popup in the editor; the top bar opens it in a window):

| Light | Dark |
|---|---|
| ![Password generator, light](screenshots/quick-generator-light.png) | ![Password generator, dark](screenshots/quick-generator-dark.png) |

**Top bar and tabs** (two open databases):

| Light | Dark |
|---|---|
| ![Top bar with tabs, light](screenshots/quick-tabs-light.png) | ![Top bar with tabs, dark](screenshots/quick-tabs-dark.png) |

**Reports** (health check, statistics, passkeys, browser statistics):

| Health check | Statistics |
|---|---|
| ![Reports, health check](screenshots/quick-reports-light.png) | ![Reports, statistics](screenshots/quick-reports-statistics-dark.png) |

**Database settings** (General and Security tabs; Remote Sync, Browser Integration and KeeShare open the
standard page):

| General | Storage, history, icons |
|---|---|
| ![Database settings](screenshots/quick-database-settings-light.png) | ![Database settings, continued](screenshots/quick-database-settings-2-dark.png) |

| Security: credentials | Security: encryption (advanced) |
|---|---|
| ![Database credentials](screenshots/quick-database-security-light.png) | ![Encryption settings](screenshots/quick-database-security-2-dark.png) |

**Settings** (every page of the standard settings: General, Security, Browser Integration, SSH Agent,
KeeShare, Shortcuts):

| General | General, continued |
|---|---|
| ![Settings](screenshots/quick-settings-light.png) | ![Settings, continued](screenshots/quick-settings-2-dark.png) |

| Browser Integration | Shortcuts |
|---|---|
| ![Browser Integration](screenshots/quick-settings-browser-dark.png) | ![Shortcuts](screenshots/quick-settings-shortcuts-light.png) |

**Appearance** (live preview, mode, themes, accent, layout; per-area colors, generator and contrast under
*Customize colors*; theme files):

| Preview and mode | Themes | Customize colors |
|---|---|---|
| ![Appearance](screenshots/quick-appearance-light.png) | ![Appearance, themes](screenshots/quick-appearance-2-dark.png) | ![Appearance, customize colors](screenshots/quick-appearance-3-light.png) |

**Tag colors** (right-click a tag in the sidebar):

| Light | Dark |
|---|---|
| ![Tag colors](screenshots/quick-tags-light.png) | ![Tag colors, dark](screenshots/quick-tags-dark.png) |

---

## Contents

1. [Try it](#1-try-it)
2. [Switching between Classic and Modern](#2-switching-between-classic-and-modern)
3. [What works](#3-what-works)
4. [Architecture](#4-architecture)
5. [Security model](#5-security-model)
6. [Theming](#6-theming)
7. [Phases](#7-phases)
8. [Dependencies and packaging](#8-dependencies-and-packaging)
9. [Testing](#9-testing)
10. [Changes in existing files](#10-changes-in-existing-files)
11. [Bringing the Modern UI into another branch](#11-bringing-the-modern-ui-into-another-branch)
12. [Risks and open questions](#12-risks-and-open-questions)
13. [Contributing upstream](#13-contributing-upstream)

---

## 1. Try it

The Modern UI lives on the branch **`feature/modern-ui`** of
[`manu-rivas/keepassxc`](https://github.com/manu-rivas/keepassxc), based on upstream `develop`.

You need the normal KeePassXC build dependencies (see [`INSTALL.md`](../INSTALL.md)) plus the Qt Quick
modules (section 8). On macOS with Homebrew Qt:

```sh
git clone https://github.com/manu-rivas/keepassxc.git
cd keepassxc
git switch feature/modern-ui

cmake -S . -B build-offline -G Ninja \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_PREFIX_PATH=/opt/homebrew/opt/qt \
  -DWITH_GUI_TESTS=ON -DKPXC_FEATURE_DOCS=OFF -DKPXC_FEATURE_NETWORK=OFF
ninja -C build-offline
```

`-DKPXC_FEATURE_MODERNUI=ON` is the default and can be omitted. With `-DKPXC_FEATURE_MODERNUI=OFF` no Qt Quick
code is built, only Classic exists and the interface selector is hidden. On Linux, drop
`CMAKE_PREFIX_PATH` (or point it at your Qt 6).

Run it with a throwaway configuration, so your real settings are not touched, and a copy of the demo database
(saving would otherwise rewrite the test fixture):

```sh
mkdir -p /tmp/kpxc-dev && cp tests/data/ModernUIDemo.kdbx /tmp/kpxc-dev/demo.kdbx
build-offline/src/KeePassXC.app/Contents/MacOS/KeePassXC \
  --config /tmp/kpxc-dev/keepassxc.ini --localconfig /tmp/kpxc-dev/keepassxc-local.ini \
  --ui=modern /tmp/kpxc-dev/demo.kdbx
```

On Linux the binary is `build-offline/src/keepassxc`. Unlock the demo database with the password **`a`**.

> If KeePassXC is already running, the new process may hand over to it (single-instance lock). Quit it first,
> or start the test instance with a private `TMPDIR` (`TMPDIR=/tmp/kpxc-dev/tmp ...`), because the lock lives
> in the temporary directory.

---

## 2. Switching between Classic and Modern

| How | Effect |
|---|---|
| *Settings → General → Interface style*: **Classic** / **Modern (preview)** | Saved in `GUI/InterfaceMode`. KeePassXC offers to restart to apply it |
| `--ui=modern` or `--ui=classic` on the command line | Applies to that launch only; never saved |
| `--ui=<anything else>` | KeePassXC prints an error and exits |

The interface modes are `classic` and `modern`. A stored `modern-quick` value (from earlier builds of this
branch) is read as `modern`. In a build without the Modern UI, `modern` is not valid: a stored value falls
back to Classic and `--ui=modern` is rejected.

**Automatic fallback.** When Modern is selected, a startup guard (`GUI/InterfaceStartupPending`) is armed
before the main window is created. If that startup never completes (for example, a crash), the next launch
falls back to Classic, saves Classic as the preference and shows a warning banner. If the QML scene cannot be
loaded (missing Qt Quick plugin, QML error), the database keeps the Classic view and a warning is logged.
`--ui=classic` always bypasses the Modern UI.

Only one interface runs per process. There is never a second unlocked copy of a database.

---

## 3. What works

- **Sidebar:** database name, lock, All Entries, reports, group tree, tags and saved searches, settings.
  Group expansion is stored in the database (`Group::isExpanded`), like the Classic tree. Right-click opens
  the group menu (same actions as the standard one). Entries can be dragged onto a group (hold Alt to copy).
- **Entry list:** avatars, secondary line, TOTP/attachment badges, entry colors, hover copy and empty states.
  Keyboard: Up/Down, Home/End, Page Up/Down, Return to edit, and type-ahead (type the start of a title).
  Right-click opens the entry menu (same actions and submenus as the standard one), double-click edits. A
  focus ring is shown when the keyboard is used.
- **Entry details:** username, masked password with optional reveal, URL, live TOTP with countdown ring,
  notes, tags, metadata and expiry warning.
- **Entry editor** (new and edit), in the details column: title with avatar, then cards for login (username,
  password with reveal, generator and strength meter), website, custom fields (add, rename, protect, reveal,
  remove; multi-line values; a protected value is masked and only editable once revealed), notes, tags
  (chips with suggestions) and expiry (switch, date, 1/3/6/12-month presets). Below them, collapsible
  sections: **Icon**, **Attachments**, **Auto-Type**, **Browser Integration**, **History** (restore or
  delete versions), **One-time password**, **Passkey**, **SSH Agent** (including an Ed25519/ECDSA/RSA key
  generator) and **Advanced** (exclude from reports, colors, UUID and times, plugin data). Escape cancels,
  Ctrl+Return saves.
- **Group editor** (edit, new and clone): name, icon (optionally applied to subgroups and entries), notes,
  expiry, search and Auto-Type as Inherit/On/Off, default Auto-Type sequence, browser integration options and
  properties. Only KeeShare, in builds that include it, opens the standard editor.
- **Top bar:** open, save, lock, password generator (opens in a small window), search field with the search
  options and help, New Entry, and one tab per open database.
- **Reports:** health check, statistics, passkeys and browser statistics, with row actions.
- **Database settings:** General and custom icons; Security with the database credentials (password, key
  file, challenge-response) and the encryption settings (basic and advanced).
- **Settings:** every page of the standard settings, as tabs. *Preferences* (⌘,) and *Tools → Password
  Generator* open the QML page and generator window.
- **Appearance:** live preview, System/Light/Dark mode, theme cards, accent, density, corners, entry icons,
  second line, palette generator, per-area colors with a contrast report, tag chip style, and `.kpxctheme`
  import/export (section 6).
- **Tag colors:** right-click a tag to give it a color or remove it. Colors are stored in the database's
  metadata custom data (`KPXC_MODERNUI_TAG_COLORS`, a JSON object of tag → `#rrggbb`, validated and
  size-limited when read), so they travel with the database; other clients ignore the entry, and KDBX 3
  supports it (no format upgrade).
- Copy toast with "Clear now", light/dark, and one QML engine shared by all open database tabs.

**Still Qt Widgets in Modern mode** (to be migrated, see section 7): the unlock screen (upstream
`DatabaseOpenWidget`, styled with `modern.qss`), the group editor's KeeShare page and the Remote Sync, Browser
Integration and KeeShare database settings, the screens shown with no database open (welcome, new database
wizard, import wizards, application settings with no unlocked database), and the window frame (status bar,
message banners, confirmation message boxes). The native macOS menu bar and the native file and color pickers
stay native.

---

## 4. Architecture

```mermaid
flowchart LR
  subgraph Existing["Existing KeePassXC (unchanged)"]
    DB[(Database)]
    DW[DatabaseWidget<br/>slots, actions, lock lifecycle]
    EV[EntryView model<br/>sort, filter, search]
    GV[GroupView model<br/>+ selection model]
    TV[TagView model]
    CB[Clipboard<br/>timeout, clearing]
  end
  subgraph Bridge["src/gui-modernui/quick (C++)"]
    QB[QuickBridge<br/>context property kpxc]
    QM[QuickEntryModel<br/>columns to roles, no password]
    QT[QuickTheme<br/>tokens from Theme/Appearance]
    IP[QuickImageProvider<br/>icons, avatars, group icons]
    ST[SecretText<br/>paints secrets in C++]
  end
  subgraph QML["qml/ (presentation only)"]
    V[DatabaseView.qml<br/>Sidebar, EntryList, EntryDetails, CopyToast]
  end
  DB --> DW
  DW --> EV & GV & TV
  EV --> QM --> QB
  GV --> QB
  TV --> QB
  CB -- updateCountdown --> QB
  QB -- properties, models --> V
  V -- requests --> QB -- existing slots --> DW
  QT --> V
  IP --> V
  ST --> V
```

### Startup flow

```
main.cpp
 ├─ parse --ui                         ─► reject invalid values
 ├─ ModernUI::resolveStartupMode()     ─► Classic or Modern for this process (arms the guard)
 ├─ MainWindow()
 │   ├─ applySettingsChanges()         ─► MainWindowChrome::apply()   (Modern only: QML top bar)
 │   └─ DatabaseWidget()  (per database)
 │       └─ end of constructor         ─► DatabaseView::install()     (Modern only: QML view)
 └─ ModernUI::markStartupComplete()    ─► disarms the guard; shows the recovery banner if needed
```

### Code layout: `src/gui-modernui/`

```
src/gui-modernui/
├── modernui.cmake             Source list, included from src/CMakeLists.txt
├── InterfaceMode.*            Classic/Modern selection, --ui override, startup guard (always built)
├── InterfaceModeComboBox.*    The "Interface style" selector in Settings (always built)
├── theme/                     Theme (design tokens, WCAG contrast), Appearance (Config-backed settings,
│                              palette generator), ThemeFiles (.kpxctheme import/export)
├── components/                Components (themed icons, entry avatars, message banner and generator
│                              page styling), CategoryListDelegate (category lists of standard pages)
├── views/                     DatabaseView (hosts the QML view), MainWindowChrome (installs the QML top bar)
├── resources/                 modern.qss (standard pages still reachable), SVG line icons, modernui.qrc
└── quick/                     The C++ bridge (QuickBridge, sessions, models, theme, image provider)
    └── qml/                   The QML scene and components (modernquick.qrc)
```

Everything except `InterfaceMode*` is built only with `KPXC_FEATURE_MODERNUI`.

**How it is hosted.** `DatabaseView::install()` runs at the end of the `DatabaseWidget` constructor. It creates
a `QuickDatabaseView`, a `QQuickWidget` that loads `qrc:/modernquick/DatabaseView.qml`, and hides the Classic
view. If the scene does not load, the Classic view stays and a warning is logged. `DatabaseView` also
redirects the standard entry and group editor actions to the QML editors, and applies `modern.qss` to the
unlock page and to the standard pages still reachable (style sheet and palette only). `MainWindowChrome`
installs the QML top bar (`QuickChrome`) and styles the toolbar edge, status bar, message banners and the
standard generator page.

**One contract.** `QuickBridge` is the only object QML talks to:

| Exposed to QML | What it is |
|---|---|
| `entryModel` | `QuickEntryModel`: an identity proxy over the hidden Classic `EntryView` model. Roles: `title`, `username`, `url`, `secondary`, `avatar`, `expired`, `hasTotp`, `hasAttachments`. The password column, notes and attribute values are not mapped. |
| `groupModel`, `groupSelectionModel` | The existing `GroupModel` and the Classic `GroupView`'s selection model, used directly by a QML `TreeView`, so selecting a group in QML is selecting it in KeePassXC. |
| `tagModel` | The existing `TagModel`. |
| Selected-entry properties | Title, username, URL, notes (empty when *Hide notes* is set), tags, expiry, modification time, attachment count, `entryHasPassword`, `entryHasTotp`, `totpPeriod`. |
| Invokable requests | `selectEntry`, `editEntry`, `copyUsername`, `copyPassword`, `copyUrl`, `copyTotp`, `openUrl`, `newEntry`, `newGroup`, `lock`, `showAllEntries`, `clearSearch`, `activateTag`, `openReports`, `openDatabaseSettings`, `openAppearance`, `openSettings`, `clearClipboard`. Each one calls the existing `DatabaseWidget` slot or `QAction`, so confirmations, clipboard timeout, auto-save and locking are upstream's. |
| Interaction requests | `showEntryContextMenu(row)` / `showGroupContextMenu(index)` open a Qt Quick mirror of `MainWindow`'s own menus; `triggerMenuItem(id)` triggers the chosen `QAction`. `isGroupExpanded` / `setGroupExpanded` use `Group::isExpanded`. `moveEntryToGroup(row, group, copy)` passes the entry model's own MIME data to `GroupModel::dropMimeData`, the same path as a drag in the Classic view. `findRow(prefix, from)` backs type-ahead. |
| `editor`, `groupEditor` | The open `QuickEntryEditor` / `QuickGroupEditor` session, or null. |
| `generator` | `QuickPasswordGenerator`, shared by the editor popup and the standalone generator window. |
| `page`, `reports`, `databaseSettings`, `settings`, `appearance`, `closePage()` | The full page shown over the entry list and details and its session object. Navigating to a group, searching, locking or replacing the database closes it. |
| `clipboardCountdown(percentage, message)` | Relay of `Clipboard::updateCountdown` (status text only). |

**Selection is shared, not copied.** The QML list's `currentIndex` is bound to `kpxc.currentRow`, which reads
the Classic `EntryView`'s current entry. Clicking calls `selectEntry(row)`, which sets the `EntryView`'s
current entry. Toolbar actions, shortcuts, auto-type and browser integration therefore keep working on the
same selection.

**Entry editor.** `QuickBridge::openEditor(entry)` / `openCreator(group)` create a `QuickEntryEditor` session;
toolbar, menu and shortcut all open it. Saving follows `EditEntryWidget::commitEntry()`:
`beginUpdate()`/`endUpdate()` on an existing entry (history item and modification time handled by `Entry`),
or a new `Entry` with a fresh UUID, the group's icon and `setGroup()`. Custom attributes owned by other
features (TOTP settings, passkey data) are preserved; because `EntryAttributes::customKeys()` leaves out the
passkey attributes, the editor reads `keys()` to keep them (regression-tested). Changing selection with
unsaved edits asks to discard. Locking or replacing the database closes the editor without saving.
Attachments are edited on a copy and committed with the entry; opening one uses
`EntryAttachments::openAttachment()`. History deletions are applied before the update, as `commitEntry()`
does; restoring loads the old values into the editor and is committed by Save.

**Advanced sections.** They reuse upstream's code paths and add no logic of their own:

- *SSH agent*: `KeeAgentSettings` (written with `toEntry()` after the attachments, as `updateEntryData()`
  does), `toOpenSSHKey()`, `sshAgent()` for add/remove/clear, and `OpenSSHKeyGen` for new keys. Only public
  data reaches QML: fingerprint, comment and public key.
- *One-time password*: the rules of `TotpSetupDialog::saveSettings()`. The secret is filled into its masked
  input on demand and read back in C++. It is written as the same attributes `Entry::setTotp()` writes,
  inside the single update, so the result is one history item, as with the standard editor.
- *Passkey*: relying party and username only. The private key never leaves the entry. Removal calls
  `Entry::removePasskey()` on save; import runs the existing `PasskeyImporter`.
- *Colors, properties, plugin data*: `setForegroundColor()`/`setBackgroundColor()`, the native color dialog,
  and the plugin-data removal confirmation of `EditWidgetProperties`.

**Group editor.** Because `EditGroupWidget` does not expose the group it loaded, an edit is taken as the
current group (what `DatabaseWidget::switchToGroupEdit()` edits), a new group is recognised by its empty name,
and a clone by its copied name. New groups are created by `QuickGroupEditor` on Save. A clone is confirmed
through `switchToMainView(true)` and then edited; cancelling removes it. Saving follows
`EditGroupWidget::apply()`: a temporary clone, then `Group::copyDataFrom()`.

**Password generator.** `QuickPasswordGenerator` configures upstream's `PasswordGenerator` /
`PassphraseGenerator` exactly as `PasswordGeneratorWidget::updateGenerator()` does and uses the same
`PasswordGenerator_*` settings. The generated password is never a property or a return value: `generate()`
writes it into the preview input and `use()` copies it into the target input, both in C++.

**Top bar, search and tabs.** `MainWindowChrome::apply()` replaces the toolbar contents with a `QuickPanel`
(a `QQuickWidget` on the shared engine) showing `TopBar.qml`. `QuickChrome` is its contract: the buttons
trigger the existing `MainWindow` actions; the search field mirrors the existing `SearchWidget`, which stays
in the toolbar with no size so its shortcuts, focus handling, options menu and help popup keep working; the
tabs mirror `DatabaseTabWidget`, whose own tab bar is hidden.

**Reports.** `QuickReports` reads the same core classes as the standard reports: `HealthChecker`,
`DatabaseStats`, the passkey attribute (presence only) and the KeePassXC-Browser custom data. Rows never
carry a password (tested). Row actions go through the same upstream calls. The online HIBP check is not
offered: this build is offline.

**Database settings.** `QuickDatabaseSettings` loads and saves the General page exactly as
`DatabaseSettingsWidgetGeneral` and manages custom icons as `DatabaseSettingsWidgetMaintenance`.

**Database credentials and encryption (security-sensitive, needs maintainer review).** The Security tab is
`QuickDatabaseSecurity` with `DatabaseSecurity.qml`. Only the widgets are replaced:

| Rule | How |
|---|---|
| Same save logic | `saveCredentials()` follows `DatabaseSettingsWidgetDatabaseKey::saveSettings()` step by step (`PasswordKey` / `FileKey` / `ChallengeResponseKey`, `setKey(newKey, true, false, false)`, quick unlock reset, `markAsModified()`). `saveEncryption()` follows `DatabaseSettingsWidgetEncryption::saveSettings()`. Order as `DatabaseSettingsDialog::save()`: General, credentials, encryption. |
| Same warnings and confirmations | All the standard pages' warnings (no password, weak password, mismatch, key file problems, hardware key, KDF rounds…), with their own texts, so translations apply. |
| Only the standard choices | Ciphers from `KeePass2::CIPHERS`, KDFs from `KDBX4_KDFS` / `KDBX3_KDFS`, the ranges of the standard spin boxes; anything else is refused or clamped. |
| The new password only lives in its inputs | Masked `PlainInput`s; QML passes the *items* to C++, which reads their `text`. The session has no password property and returns no secret. Leaving the editor clears the inputs; locking destroys them. |
| Untouched means unchanged | Saving without touching the Security tab does not change or re-transform the key (tested). |

Hardware keys are detected on request (`YubiKey::findValidKeysAsync()`); there is a refresh button but no
hot-plug listener.

**Application settings.** `QuickSettings` shows every page of the standard settings as tabs, with the same
`Config` keys and the rules of `ApplicationSettingsWidget` (inverted keys, settings managed by the
organization shown but never written, value ranges, restart prompts). Browser Integration goes through
`BrowserSettings` and `browserService()->setEnabled()`; SSH Agent and KeeShare follow their standard pages;
shortcuts keep changes pending until Save, with the conflict question of `ShortcutSettingsPage`. Only ids from
a fixed table are written. Two hooks at the start of `MainWindow::switchToSettings()` and
`togglePasswordGenerator()` call `MainWindowChrome::openPage()`; with no unlocked database on screen,
Preferences opens the standard settings.

**Context menus.** `QuickContextMenu` mirrors `MainWindow`'s existing `QMenu`s. It emits `aboutToShow` on the
menu and its submenus, so `MainWindow` fills the dynamic submenus (attributes, TOTP, tags, Auto-Type
sequences), then hands QML the visible actions. Picking an item triggers the same `QAction` once the menu has
closed. Locking or replacing the database closes the menu.

**One engine.** All tabs share one `QQmlEngine` (reference-counted, destroyed with the last view, before
`QApplication`), with `theme` and the image provider registered once. Each tab gets its own child context
(`kpxc`) and image key, so URLs from different databases never collide.

### Extending it

- **New QML screen or component:** add it under `src/gui-modernui/quick/qml/` and register it in
  `modernquick.qrc`; C++ sessions go in `src/gui-modernui/quick/` and are listed in `modernui.cmake`.
- **New icon:** add an SVG to `src/gui-modernui/resources/icons/` and register it in `modernui.qrc`.
- **New design token:** add it in `theme/Theme.*` and expose it through `QuickTheme`.
- **New setting:** add a `GUI_Modern*` key in `src/core/Config.{h,cpp}` and expose it through
  `theme/Appearance.*`, which notifies the views so they update live.
- Strings use `qsTr()` in QML and `tr()` in C++. Run `release-tool.py i18n lupdate` to update
  `share/translations/`.

---

## 5. Security model

These rules apply to every phase. They are enforced by code structure and checked by tests.

| Rule | How |
|---|---|
| Protected components are not modified | Crypto, KDF, KDBX, database authentication, secure memory, YubiKey, browser protocol, password generator, TOTP, passkeys. Nothing under `src/crypto`, `src/format`, `src/keys`, `src/browser`, `src/fdosecrets`, `src/sshagent` or `src/quickunlock` is touched |
| Secrets are never QML properties, binding values, model roles, invokable return values, tooltips or accessible text | Passwords and TOTP codes are read only by `QuickBridge::secretValue()`, a plain C++ method that is neither `Q_INVOKABLE` nor a property. `SecretText` (a `QQuickPaintedItem`) calls it inside `paint()` and keeps the value only in a local string for that call. |
| Masked by default; the masked length does not reveal the real length | `SecretText` draws a fixed 10 bullets while not revealed. |
| Reveal follows the existing settings | The reveal button exists only when *Hide passwords in the entry preview panel* is off. TOTP visibility follows *Hide TOTP in the entry preview panel*. Selecting another entry hides the password again. |
| Clipboard, timeout and clearing are upstream's | Copy buttons call `DatabaseWidget::copy*()`. The toast only mirrors `Clipboard::updateCountdown`. "Clear now" calls `Clipboard::clearCopiedText()`. |
| Locking clears the view | The bridge listens to `databaseReplaced`/`databaseUnlocked`. After a lock there is no current entry, so every property is empty and `secretValue()` returns nothing. Open editors and pages are closed and their inputs destroyed. |
| No network | QML and images come from Qt resources and an in-process image provider. No `NetworkAccessManager` is used, and the build keeps `KPXC_FEATURE_NETWORK=OFF`. |
| One interface per process | `modern` is chosen once at startup with the crash guard. |
| No database content in logs | The view logs only QML load errors (file, line, message). Bindings never read secrets, so a binding warning cannot print one. |
| Unlock screen | Upstream `DatabaseOpenWidget`, styling only. |

`testguimodernui::testSecretsNeverExposedToQml` walks every property of every object and item in the scene,
plus the bridge, with the password masked **and revealed**, and fails if the password or the current TOTP
code appears anywhere. It also asserts that `secretValue` is not in the bridge's meta-object.

**Editing secrets (needs maintainer review).** In the editors the password and protected field values must
live in an input item, as they live in a `QLineEdit` in the standard editors. They are kept **only** there:

| Rule | How |
|---|---|
| C++ writes the value straight into the input | `QuickEntryEditor::fillPassword(item)` / `fillField(index, item)` set the item's `text` from C++. The session object has no password or value property. |
| C++ reads it back on save | `save(form)` receives the *input items* and reads their `text` in C++. QML never copies the value into another property, binding or model. |
| Masked by default, OS hints set | `echoMode: TextInput.Password` until the eye button is pressed. `inputMethodHints` include `ImhSensitiveData` and `ImhNoPredictiveText`. |
| Destroyed when editing ends | The editor is created by a `Loader`. Save, cancel, lock or database replacement deactivate it before the session is released. |
| Generator and strength are upstream's | `PasswordGenerator`/`PassphraseGenerator` and `PasswordHealth`. |

`testEditorSecretsOnlyInInputs` checks that the password is in the masked input and in no other property of
the bridge, the session or any other item of the scene. A dedicated C++ secret-input item (no undo history,
explicit wipe) is still an option if maintainers prefer it over `TextInput`.

---

## 6. Theming

The Modern UI does not depend on style sheets:

- **Components own their look.** QML components (`IconButton`, `TextButton`, `NavItem`, `DetailField`,
  `EmptyState`, `CopyToast`, `TotpRing`, …) read `theme.*` directly. There is no cascade, no selector
  precedence and no native-style interaction (Qt Quick Controls *Basic* is the neutral base).
- **Design tokens.** `QuickTheme` (context property `theme`) builds typed palettes (`theme.main`,
  `theme.sidebar`, `theme.list`, `theme.details`) from `Theme::current()` and `Theme::forPanel()`, plus radii,
  row heights, avatar size and fonts from `Appearance`. A change in Appearance or in the application theme
  calls `refresh()`; QML bindings update without restyling anything.
- **`modern.qss`** only styles the Widgets pages still reachable in Modern mode (unlock screen, standard pages,
  window frame) with the same tokens. It goes away as those pages move to QML.
- **Next step:** turn the components into a small custom Controls style (`Button`, `TextField`, `CheckBox`,
  `ComboBox`, `ScrollBar`, `Menu`, …) so new screens get the look for free.

### Appearance page and theme files

The Appearance page (`AppearancePage.qml`) is a page session of the bridge: `kpxc.appearance`
(`QuickThemeEditor`), closed by *Done*, by navigation or by locking. Every change is saved through
`Appearance` (the `GUI/Modern*` keys) and applies at once. `Theme` enforces WCAG contrast (≥ 4.5:1) for any
background, so text and warnings stay readable whatever colors are picked; the page shows the measured
ratios. The generator (`Appearance::generatePanelColors(tint, intensity)`) builds matching light and dark
backgrounds for every area from one color. The mode tiles set the application theme through the existing
*View → Theme* actions, and area colors are edited for the mode in use. The tag chip style
(`GUI/ModernTagStyle`, `GUI/ModernTagTint`) is part of the page and of theme files.

A theme file (`.kpxctheme`) is JSON:

```json
{
  "format": "keepassxc-modern-theme", "version": 1, "name": "Ocean",
  "accent": "blue", "density": "comfortable", "corners": "round", "avatars": "initials", "secondaryLine": true,
  "light": { "topbar": "#f4f7fb", "sidebar": "#eef3f9", "list": "#ffffff", "details": "#fbfcfe", "cards": "#ffffff" },
  "dark":  { "topbar": "#141a22", "sidebar": "#18202a", "list": "#121820", "details": "#151c25", "cards": "#1c2530" }
}
```

It is **data only**: at most 64 KiB; colors must be `#rrggbb`; accent, density, corners and avatars come from
fixed lists (anything else falls back to the default); the name is one line of at most 64 characters; unknown
keys are ignored. A theme never contains database data, and no QML, JavaScript or style sheet is ever loaded
from a file.

---

## 7. Phases

| Phase | Scope | Security-sensitive? | Status |
|---|---|---|---|
| **Q0–Q3** | Build option and mode, three-column view, entry and group editors, theme editor and theme files, context menus, keyboard, password generator | Display and editing of secrets (`SecretText`, secrets only in inputs) | **Done.** Secret input approach needs maintainer review |
| **Q5** | Top bar and tabs, search, reports, database settings (General, icons, credentials, encryption), application settings | **Yes**: credentials and encryption (same save logic and warnings as the standard pages) | **Done.** Needs maintainer review |
| **Migration** | Remove the Qt Widgets Modern renderer; the Qt Quick interface becomes the Modern UI (`KPXC_FEATURE_MODERNUI`, default ON) | No | **Done** |
| **Q4** | Unlock screen | **Yes**: authentication, key file, YubiKey, Touch ID | Needs explicit maintainer approval; same `DatabaseOpenWidget` logic behind a bridge |
| **Next** | Remaining standard pages: group KeeShare, Remote Sync / Browser Integration / KeeShare database settings; screens with no database open (welcome, new database wizard, import wizards, settings); message banners and confirmations | Settings touch security options | Planned |
| **Q6** | Window shell: `QQuickWindow` instead of `QMainWindow`, status bar, tray, dialogs | Window capture protection, auto-type focus | Planned. Classic stays available |

Classic stays the default throughout. Dropping Qt Widgets entirely is only realistic after Q6, and only if
Classic itself is also moved. That is a project decision for the maintainers.

---

## 8. Dependencies and packaging

- **Qt modules** (only with `KPXC_FEATURE_MODERNUI`): `Qml`, `Quick`, `QuickControls2`, `QuickWidgets`. Qt
  Quick 6.5 or newer is required (QML `TreeView`), checked at configure time. Homebrew Qt 6.12 provides all
  of them. Use `-DKPXC_FEATURE_MODERNUI=OFF` to build without them.
- **No new third-party dependencies.**
- **macOS bundle:** `cmake/KPXCMacDeployHelpers.cmake` passes `-qmldir=src/gui-modernui/quick/qml` to
  `macdeployqt` when the option is on, so the QML imports are deployed. The size impact has not been
  measured.
- **Translations:** `release-tool.py i18n lupdate` also scans `.qml` files.
- **Linux/Windows:** not built or tested yet. Distributions need the Qt Quick packages unless they turn the
  option off.

---

## 9. Testing

```sh
ninja -C build-offline
./build-offline/tests/testinterfacemode          # selection, --ui, crash guard, legacy modern-quick value
./build-offline/tests/gui/testguimodernui        # the Modern UI
KPXC_MODERNUI_SCREENSHOT_DIR=/tmp/shots ./build-offline/tests/gui/testguimodernui testScreenshots
(cd build-offline && ctest -E "^testgui$|^testguibrowser$")
```

`testinterfacemode` is always built; in a build with the option off it skips the Modern cases.
`testguimodernui` is built only with the option. The screenshot test is skipped unless
`KPXC_MODERNUI_SCREENSHOT_DIR` is set. The demo database is generated from `tests/data/ModernUIDemo.py` (all
data is fake).

`testguimodernui` covers: the scene loads with no QML errors and replaces the Classic view; selection is
shared both ways (including a real mouse click and group selection); no secret is reachable from QML (masked
and revealed); masking and re-masking on selection change; the copy toast; locking clears the details and
closes the editor; theme changes reach QML. Entry editor: edit and new, cancel and discard prompts, save with
a history item keeping TOTP and passkey attributes, validation, multi-line fields, secrets only in inputs,
icon, Auto-Type, browser options, attachments, history, one-time password, SSH agent (no real agent is
contacted), colors, plugin data and passkeys. Group editor: edit, new, clone + cancel, icon applied to
children, properties and plugin data. Also the password generator, top bar, search and tabs, the standalone
generator window, menu actions opening the QML pages, reports, database settings, credentials (the file
reopened with the new password and key file, warnings refused without touching the key) and encryption
(reopened with ChaCha20 and Argon2id), application settings, context menus, delete to the recycle bin, entry
colors, group expansion, moving entries between groups, keyboard, two tabs sharing one engine, theme files
(round-trip and rejection of invalid or oversized files), readable generated palettes, the Appearance page
and tag colors.

Results on this machine (macOS, Apple Silicon, Qt 6.12): `testguimodernui` 57 pass, 1 skipped (screenshots).

**Not tested yet:** Linux and Windows, screen readers (VoiceOver and others), YubiKey hardware, and a full
`testgui`/`testguibrowser` run on an idle desktop (they run in Classic mode, where no Modern code runs).

---

## 10. Changes in existing files

All Modern UI code lives in `src/gui-modernui/`. Outside it, compared with upstream `develop`: **160 added
lines in 14 files and one changed line**, no `.ui` file changed. Each hook is marked with a `Modern UI`
comment.

| File | Change |
|---|---|
| `CMakeLists.txt` | `KPXC_FEATURE_MODERNUI` option (ON), feature summary line, `find_package` of the Qt Quick modules and the Qt Quick 6.5 check when ON |
| `src/config-keepassx.h.in` | `#cmakedefine KPXC_FEATURE_MODERNUI` |
| `src/CMakeLists.txt` | `include(gui-modernui/modernui.cmake)` after `gui_SOURCES`; `target_link_libraries(keepassxc_gui ${modernui_LIBRARIES})` (empty unless ON) |
| `cmake/KPXCMacDeployHelpers.cmake` | `-qmldir` for `macdeployqt` when ON |
| `src/main.cpp` | `--ui` option (`classic|modern`) and validation; `resolveStartupMode()` before `MainWindow`; `markStartupComplete()` and the recovery banner after it |
| `src/gui/DatabaseWidget.cpp` | Inside `#ifdef KPXC_FEATURE_MODERNUI`: end of the constructor, `DatabaseView::install()` in Modern mode. Also includes `config-keepassx.h` |
| `src/gui/MainWindow.cpp` | Inside `#ifdef KPXC_FEATURE_MODERNUI`: start of `switchToSettings()` and `togglePasswordGenerator()`, `MainWindowChrome::openPage()`; end of `applySettingsChanges()`, `MainWindowChrome::apply()` in Modern mode |
| `src/gui/ApplicationSettingsWidget.{h,cpp}` | "Interface style" row (hidden when the Modern UI is not built), load/save and restart prompt |
| `src/core/Config.{h,cpp}` | `GUI/InterfaceMode` (roaming), `GUI/InterfaceStartupPending` (local) and the `GUI/Modern*` appearance keys (roaming) |
| `tests/CMakeLists.txt` | `testinterfacemode` target |
| `tests/gui/CMakeLists.txt` | `testguimodernui` target when ON |
| `release-tool.py` | `lupdate` also scans `.qml` (the one changed line) |

`share/translations/keepassxc_en.ts` is regenerated with `release-tool.py i18n lupdate`.

The two view hooks look like this:

```cpp
// src/gui/DatabaseWidget.cpp, end of the constructor
#ifdef KPXC_FEATURE_MODERNUI
    // Modern UI: present the view page with the Qt Quick interface
    if (ModernUI::isModern(ModernUI::currentMode())) {
        ModernUI::DatabaseView::install(this, hbox, m_mainSplitter, m_groupView, m_tagView, m_entryView);
    }
#endif

// src/gui/MainWindow.cpp, end of applySettingsChanges()
#ifdef KPXC_FEATURE_MODERNUI
    // Modern UI: Qt Quick top bar in place of the toolbar and tab bar
    if (ModernUI::isModern(ModernUI::currentMode())) {
        ModernUI::MainWindowChrome::apply(m_ui->toolBar, m_ui->tabWidget);
    }
#endif
```

In Classic mode these conditions are false, so no Modern code runs; with the option off it is not compiled.

---

## 11. Bringing the Modern UI into another branch

The Modern UI is the series of commits `develop..feature/modern-ui`, on top of upstream `develop`
`cd422365`. To bring it into your own branch:

```sh
git remote add modern https://github.com/manu-rivas/keepassxc.git
git fetch modern feature/modern-ui
git switch -c my-branch origin/develop                    # or your own base
git cherry-pick $(git merge-base origin/develop modern/feature/modern-ui)..modern/feature/modern-ui
```

Conflicts, if any, are limited to the hook lines listed in [section 10](#10-changes-in-existing-files) and to
`share/translations/keepassxc_en.ts` (regenerate it with `release-tool.py i18n lupdate` instead of
resolving it by hand). Because all hooks are additions, resolving them means keeping both sides. Afterwards,
rebuild and run `testinterfacemode` and `testguimodernui` (see [section 9](#9-testing)).

To remove the Modern UI, build with `-DKPXC_FEATURE_MODERNUI=OFF`, or delete `src/gui-modernui/` and the hook
lines.

---

## 12. Risks and open questions

- **Secret input in QML.** The editors use a masked `TextInput` filled and read from C++ (section 5). Is that
  acceptable to maintainers, or do they want a dedicated C++ input item?
- **Accessibility.** Qt Quick accessibility on macOS is good but different from Widgets. Every screen needs a
  VoiceOver pass.
- **Rendering backend.** `QQuickWidget` renders through an offscreen RHI target. It works on Apple Silicon
  (Metal) here. Software rendering and remote-desktop setups need checking.
- **Screen capture protection.** The window-level protection is unchanged (same `QMainWindow`). Q6 must carry
  it over to a `QQuickWindow`.
- **Unsaved drafts on lock.** Locking closes the QML editors without saving; upstream's editor asks "Discard
  changes and lock?". Blocking a lock would need an upstream change.
- **Forcing Light while macOS is in dark mode** leaves the native title bar and menus dark (existing upstream
  behavior).

---

## 13. Contributing upstream

This guide and `docs/screenshots/` can be dropped from the branch before a pull request. Upstream would get
the content in the PR description, with the screenshots as attachments.

Following [`.github/CONTRIBUTING.md`](../.github/CONTRIBUTING.md):

- **Discuss first.** Open a feature-request issue (or ask in Matrix `#keepassxc-dev`) with this guide and the
  screenshots, to agree on scope, on the Qt Quick dependency and on how to split the work.
- **Possible split:** (1) interface selection, (2) bridge and main view, (3) editors, (4) top bar, reports
  and settings, (5) appearance and theme files. The security-sensitive parts (secret inputs, database
  credentials and encryption) need dedicated review.
- **Disclose AI use.** Most of this work was written with Claude Code (Anthropic), model Claude Opus 5.5, and
  the PR must say so.
- **Before the PR:** test on Linux and Windows, and compare `testgui`/`testguibrowser` with unmodified
  `develop` on an idle desktop.
