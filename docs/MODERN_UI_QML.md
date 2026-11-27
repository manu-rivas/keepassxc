# Modern UI on Qt Quick: migration plan

KeePassXC developers have said they would like to move away from Qt Widgets and the theming problems that
come with it (QSS precedence, palette and style interactions, per-platform style quirks). This document
proposes how the Modern UI could move to **Qt Quick / QML** step by step, without risking KeePassXC's
security properties. The first step is already implemented on the branch `feature/modern-ui-qml`.

> Status: **experimental, opt-in, off by default.** Built only with `-DKPXC_FEATURE_MODERNUI_QUICK=ON` and
> selected with `--ui=modern-quick`. Classic and the Widgets Modern UI are unchanged. All screenshots use the
> synthetic database `tests/data/ModernUIDemo.kdbx` (password `a`) and are off-screen renders made by the
> GUI tests (`QWidget::grab()`).

| Light | Dark |
|---|---|
| ![Qt Quick view, light](screenshots/quick-light.png) | ![Qt Quick view, dark](screenshots/quick-dark.png) |

![Copy feedback in the Qt Quick view](screenshots/quick-toast-dark.png)

**Entry editor** (1Password / Proton Pass style, in the details column):

| Light | Dark |
|---|---|
| ![Qt Quick entry editor, light](screenshots/quick-editor-light.png) | ![Qt Quick entry editor, dark](screenshots/quick-editor-dark.png) |

**Group editor**:

| Light | Dark |
|---|---|
| ![Qt Quick group editor, light](screenshots/quick-group-editor-light.png) | ![Qt Quick group editor, dark](screenshots/quick-group-editor-dark.png) |

**Entry editor, advanced sections** (one-time password, passkey, SSH agent):

| Light | Dark |
|---|---|
| ![Qt Quick editor advanced sections, light](screenshots/quick-editor-advanced-light.png) | ![Qt Quick editor advanced sections, dark](screenshots/quick-editor-advanced-dark.png) |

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

1. [Goals and non-goals](#1-goals-and-non-goals)
2. [Try it](#2-try-it)
3. [Architecture](#3-architecture)
4. [Security model](#4-security-model)
5. [Theming without QSS](#5-theming-without-qss)
6. [Phases](#6-phases)
7. [Dependencies and packaging](#7-dependencies-and-packaging)
8. [Testing](#8-testing)
9. [Risks and open questions](#9-risks-and-open-questions)
10. [What the Qt Quick phases change in existing files](#10-what-the-qt-quick-phases-change-in-existing-files)

---

## 1. Goals and non-goals

**Goals**

- Render the Modern UI with Qt Quick, so its look is defined by design tokens and QML components instead of
  style sheets layered over native widget styles.
- Keep **one source of truth** for data and behavior: `Database`, `DatabaseWidget`, the existing models
  (`EntryModel`, `GroupModel`, `TagModel`), actions and slots. QML only presents and *requests*.
- Keep **one source of truth** for design: the same `Theme`/`Appearance` tokens drive Widgets and QML during
  the transition.
- Migrate **one surface at a time**, each behind the opt-in mode, each with a working Widgets fallback.
- Never weaken a security property (section 4).

**Non-goals (for now)**

- No change to crypto, KDF, KDBX, authentication, secure memory, YubiKey, browser protocol, password
  generator, TOTP or passkey code.
- No QML in the unlock flow until maintainers approve it (phase Q4).
- No QML or JavaScript loaded from user files. Theme files are data only (section 5).
- No big-bang rewrite: the 72 `.ui` files and ~60 widget classes stay until each one has a reviewed
  replacement.

---

## 2. Try it

```sh
git switch feature/modern-ui-qml
cmake -S . -B build-quick -G Ninja \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_PREFIX_PATH=/opt/homebrew/opt/qt \
  -DWITH_GUI_TESTS=ON -DKPXC_FEATURE_DOCS=OFF -DKPXC_FEATURE_NETWORK=OFF \
  -DKPXC_FEATURE_MODERNUI_QUICK=ON
ninja -C build-quick

# Throwaway config and a copy of the demo database (saving would otherwise rewrite the test fixture);
# opens the Qt Quick view for this launch only
mkdir -p /tmp/kpxc-dev && cp tests/data/ModernUIDemo.kdbx /tmp/kpxc-dev/demo.kdbx
build-quick/src/KeePassXC.app/Contents/MacOS/KeePassXC \
  --config /tmp/kpxc-dev/keepassxc.ini --localconfig /tmp/kpxc-dev/keepassxc-local.ini \
  --ui=modern-quick /tmp/kpxc-dev/demo.kdbx
```

It can also be chosen in *Settings → General → Interface style → Modern, Qt Quick (experimental)*. That
entry exists only in builds with the option. A stored `modern-quick` preference read by a build without it
falls back to Classic.

What works now:

- **Sidebar:** database name, lock, All Entries, reports, group tree, tags and saved searches, settings.
  Group expansion is stored in the database (`Group::isExpanded`), like the Classic tree. Right-click opens
  the group menu (Qt Quick, same actions as the standard one). Entries can be dragged onto a group (hold Alt to copy).
- **Entry list:** avatars, secondary line, TOTP/attachment badges, hover copy and empty states. Keyboard:
  Up/Down, Home/End, Page Up/Down, Return to edit, and type-ahead (type the start of a title). Right-click
  opens the entry menu (Qt Quick, same actions and submenus as the standard one), double-click edits. A focus ring is shown when the keyboard is used.
- **Entry details:** username, masked password with optional reveal, URL, live TOTP with countdown ring,
  notes, tags, metadata and expiry warning. A short fade plays when the selection changes.
- **Entry editor** (new and edit), in the details column: big title with avatar, then cards for login
  (username, password with reveal, generator and strength meter), website, custom fields (add, rename,
  protect, reveal, remove; values can span several lines, and a protected value is masked and only
  editable once revealed, as in the standard editor), notes, tags (chips with suggestions) and expiry (switch, date, 1/3/6/12-month
  presets). Below them, collapsible sections: **Icon** (standard and custom icons, add an image),
  **Attachments** (add, open, save, rename, remove), **Auto-Type** (on/off, custom sequence, window
  associations), **Browser Integration** (per-entry options; options set by the group are locked),
  **History** (restore a previous version into the editor, delete one or all), **One-time password** (set
  up, edit or remove; default, Steam or custom algorithm/step/digits), **Passkey** (website and username;
  remove, or import with the existing importer), **SSH Agent** (key from an attachment or a file, fingerprint,
  comment and public key, decrypt, add/remove/clear in the agent, agent options, and an inline Ed25519/ECDSA/RSA
  key generator) and **Advanced** (exclude from reports, text and background colors, UUID and times, plugin
  data). Escape cancels, Ctrl+Return saves. Nothing opens the standard editor any more.
- **Group editor** (edit, new and clone), in the details column: icon and big name, notes, expiry, search and
  Auto-Type as Inherit/On/Off, default Auto-Type sequence, icon (optionally applied to subgroups and
  entries), browser integration options, and properties (UUID, times, plugin data). Only KeeShare, in builds
  that include it, opens the standard editor.
- **Appearance** (sidebar, a page of the main window): live preview, System/Light/Dark mode, theme cards
  drawn in each palette's colors, accent, density, corners, entry icons and the second line; under
  *Customize colors* the palette generator, per-area colors and a live contrast report; the tag chip style
  (subtle, filled or outline; gray or accent for tags without a color); import/export of `.kpxctheme` files.
- **Tag colors:** right-click a tag in the sidebar to give it a color (swatches or any color) or to remove it
  (*Remove Tag* / *Remove Search*, with the standard confirmation). Chips in the details and the editor and
  the sidebar icon use it, with the text kept readable. The colors are stored in the database's metadata
  custom data (`KPXC_MODERNUI_TAG_COLORS`, a JSON object of tag → `#rrggbb`, validated and size-limited when
  read), so they travel with the database; other clients keep the entry and ignore it, and KDBX 3 supports it
  (no format upgrade). The chip style is an application setting (`GUI/ModernTagStyle`, `GUI/ModernTagTint`)
  and part of theme files.
- **Top bar:** open, save, lock, password generator (opens in a small window), search field with the search
  options and help, New Entry, and one tab per open database.
- **Reports** (sidebar): health check, statistics, passkeys and browser statistics, with row actions.
- **Database settings** (sidebar): General and custom icons; Security with the database credentials
  (password, key file, challenge-response) and the encryption settings (basic and advanced).
- **Settings** (sidebar): every page of the standard settings, as tabs: General, Security, Browser
  Integration, SSH Agent, KeeShare and Shortcuts.
- Copy toast with "Clear now", light/dark, and one QML engine shared by all open database tabs.

---

## 3. Architecture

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

**How it is hosted.** `DatabaseView` (the Widgets Modern view) is still installed by the same hook at the end
of the `DatabaseWidget` constructor. In `modern-quick` mode it creates a `QuickDatabaseView`, a
`QQuickWidget` that loads `qrc:/modernquick/DatabaseView.qml`. If the scene loads, the Widgets columns are
hidden. If it does not (missing Qt Quick plugin, QML error), they stay visible and a warning is logged.
That is the runtime fallback. The unlock page stays a Widgets page of the same `DatabaseWidget` stack.

**One contract.** `QuickBridge` is the only object QML talks to:

| Exposed to QML | What it is |
|---|---|
| `entryModel` | `QuickEntryModel`: an identity proxy over the hidden Classic `EntryView` model. Roles: `title`, `username`, `url`, `secondary`, `avatar`, `expired`, `hasTotp`, `hasAttachments`. The password column, notes and attribute values are not mapped. |
| `groupModel`, `groupSelectionModel` | The existing `GroupModel` and the Classic `GroupView`'s selection model, used directly by a QML `TreeView`, so selecting a group in QML is selecting it in KeePassXC. |
| `tagModel` | The existing `TagModel`. |
| Selected-entry properties | Title, username, URL, notes (empty when *Hide notes* is set), tags, expiry, modification time, attachment count, `entryHasPassword`, `entryHasTotp`, `totpPeriod`. |
| Invokable requests | `selectEntry`, `editEntry`, `copyUsername`, `copyPassword`, `copyUrl`, `copyTotp`, `openUrl`, `newEntry`, `newGroup`, `lock`, `showAllEntries`, `clearSearch`, `activateTag`, `openReports`, `openDatabaseSettings`, `openAppearance`, `openSettings`, `clearClipboard`. Each one calls the existing `DatabaseWidget` slot or `QAction`, so confirmations, clipboard timeout, auto-save and locking are upstream's. |
| Interaction requests | `showEntryContextMenu(row)` / `showGroupContextMenu(index)` select the item and open a Qt Quick mirror of `MainWindow`'s own entry or group menu (see *Context menus* below); `triggerMenuItem(id)` triggers the chosen `QAction`. `isGroupExpanded` / `setGroupExpanded` use `Group::isExpanded`. `moveEntryToGroup(row, group, copy)` passes the entry model's own MIME data to `GroupModel::dropMimeData`, the same path as a drag in the Classic view. `findRow(prefix, from)` backs type-ahead. |
| `editor`, `groupEditor` | The open `QuickEntryEditor` / `QuickGroupEditor` session, or null. See below. |
| `generator` | `QuickPasswordGenerator`, shared by the editor popup and the standalone generator window. |
| `page`, `reports`, `databaseSettings`, `settings`, `closePage()` | The full page shown over the entry list and details (`"reports"`, `"databaseSettings"`, `"settings"`) and its session object. Navigating to a group, searching, locking or replacing the database closes it. |
| `clipboardCountdown(percentage, message)` | Relay of `Clipboard::updateCountdown` (status text only). |

**Selection is shared, not copied.** The QML list's `currentIndex` is bound to `kpxc.currentRow`, which reads
the Classic `EntryView`'s current entry. Clicking calls `selectEntry(row)`, which sets the `EntryView`'s
current entry. Toolbar actions, shortcuts, auto-type and browser integration therefore keep working on the
same selection.

**Entry editor.** `QuickBridge::openEditor(entry)` / `openCreator(group)` create a `QuickEntryEditor` session.
`DatabaseView` redirects the standard edit and new-entry actions there in `modern-quick` mode, so toolbar,
menu and shortcut all open the QML editor. The session exposes the non-secret fields as constant
properties. Saving follows `EditEntryWidget::commitEntry()`: `beginUpdate()`/`endUpdate()` on an existing
entry (history item and modification time handled by `Entry`), or a new `Entry` with a fresh UUID, the
group's icon and `setGroup()`. Custom attributes owned by other features (TOTP settings, passkey data) are
preserved. Changing selection with unsaved edits asks to discard. Locking or replacing the database closes
the editor without saving. Attachments are edited on a copy and committed with the entry; opening one uses
upstream's `EntryAttachments::openAttachment()` (same temporary-file handling as the standard editor).
History deletions are applied before the update, as `commitEntry()` does; restoring loads the old values
into the editor and is committed by Save.

**Advanced sections.** They reuse upstream's code paths and add no logic of their own:

- *SSH agent*: `KeeAgentSettings` (written with `toEntry()` after the attachments, as `updateEntryData()`
  does), `toOpenSSHKey()` with the username and the password read from its input in C++, `sshAgent()` for
  add/remove/clear, and `OpenSSHKeyGen` for new keys. A new key goes into the attachments being edited, named
  as the standard editor names it. Only public data reaches QML: fingerprint, comment and public key.
- *One-time password*: the rules of `TotpSetupDialog::saveSettings()` (Base32 check, Steam/custom settings,
  legacy format upgraded only for custom settings). The secret is filled into its masked input on demand and
  read back in C++. It is written as the same attributes `Entry::setTotp()` writes, inside the single update:
  `setTotp()` opens its own update and cannot be nested, so the result is one history item, as with the
  standard editor.
- *Passkey*: relying party and username only. The private key never leaves the entry. Removal calls
  `Entry::removePasskey()` on save; import saves, closes the editor and runs the existing `PasskeyImporter`
  on the selected entry.
- *Colors, properties, plugin data*: `setForegroundColor()`/`setBackgroundColor()`, the native color dialog,
  and the plugin-data removal confirmation of `EditWidgetProperties`, applied on save.

**Passkeys are preserved.** `EntryAttributes::customKeys()` leaves out the passkey attributes, so the editors
read `keys()` to find the attributes they must keep. Before this fix, saving an entry with a passkey in either
Modern editor (Widgets or Qt Quick) dropped the passkey. Both editors now have a regression test.

**Group editor.** `DatabaseView` also redirects the standard group editor. Because `EditGroupWidget` does
not expose the group it loaded, an edit is taken as the current group (that is what
`DatabaseWidget::switchToGroupEdit()` edits), a new group is recognised by its empty name, and a clone by
its copied name. New groups are created by `QuickGroupEditor` on Save (fresh UUID, attached to the
parent). A clone is confirmed through `switchToMainView(true)` and then edited; cancelling removes it.
Saving follows `EditGroupWidget::apply()`: a temporary clone, then `Group::copyDataFrom()`.

**Password generator.** `QuickPasswordGenerator` configures upstream's `PasswordGenerator` /
`PassphraseGenerator` exactly as `PasswordGeneratorWidget::updateGenerator()` does and reads and writes the
same `PasswordGenerator_*` settings. The generated password is never a property or a return value:
`generate()` writes it into the preview input and `use()` copies it into the target input, both in C++. The
editor shows it as a popup; the top bar opens it in a small window (`QuickGeneratorDialog`).

**Top bar, search and tabs.** In `modern-quick` mode `MainWindowChrome::apply()` replaces the toolbar contents
with a `QuickPanel` (a `QQuickWidget` on the shared engine) showing `TopBar.qml`. `QuickChrome` is its
contract: the buttons trigger the existing `MainWindow` actions; the search field mirrors the existing
`SearchWidget`, which stays in the toolbar with no size so that its shortcuts, focus handling, search options
menu and help popup keep working; the tabs mirror `DatabaseTabWidget`, whose own tab bar is kept hidden.
Tooltips are native `QToolTip`s because a Qt Quick popup cannot leave the 56 px bar.

**Reports.** `QuickReports` reads the same core classes as the Widgets reports: `HealthChecker` (health
check, same selection and order), `DatabaseStats` (statistics, same rows and warnings), the passkey
attribute (presence only) and the KeePassXC-Browser custom data. Rows carry titles, paths, scores and
reasons, never a password (tested). Row actions are the ones of the Widgets reports: edit (opens the QML
editor), exclude from reports, expire, delete (with the usual confirmation), export or import a passkey and
remove browser data, each through the same upstream call. The online HIBP check is not offered: this build
is offline.

**Database settings.** `QuickDatabaseSettings` loads and saves the General page exactly as
`DatabaseSettingsWidgetGeneral` (name, description, default username, unlock-screen name/color/icon, recycle
bin with the same delete-or-keep question, compression, history limits with truncation, autosave delay) and
manages custom icons as `DatabaseSettingsWidgetMaintenance` (delete selected with the in-use confirmation,
purge unused). Remote Sync, Browser Integration and KeeShare open the standard page.

**Database credentials and encryption (security-sensitive, needs maintainer review).** The Security tab is
`QuickDatabaseSecurity` with `DatabaseSecurity.qml`. Only the widgets are replaced; nothing about the
cryptography is decided in the fork:

| Rule | How |
|---|---|
| Same save logic | `saveCredentials()` follows `DatabaseSettingsWidgetDatabaseKey::saveSettings()` step by step: unchanged key returns early, the three components keep / remove / edit like `KeyComponentWidget`'s pages, `PasswordKey` / `FileKey` / `ChallengeResponseKey` are created the same way, then `setKey(newKey, true, false, false)`, the quick unlock reset and `markAsModified()`. `saveEncryption()` follows `DatabaseSettingsWidgetEncryption::saveSettings()`: basic mode benchmarks the current KDF and stores the decryption time; advanced mode sets the cipher, removes the stored time and calls `changeKdf()`. Order as `DatabaseSettingsDialog::save()`: General, credentials, encryption. |
| Same warnings and confirmations | No password set (same `QMessageBox`, Cancel by default), minimum password quality, weak password, passwords do not match, key file errors and old format, the database as its own key file, a `.kdbx` key file, hardware key not found or without challenge-response, no key at all, too many Argon2 rounds, too few AES-KDF rounds, KDF unchanged. All texts are the standard pages' own, so their translations apply. |
| Only the standard choices | Ciphers from `KeePass2::CIPHERS`, KDFs from `KDBX4_KDFS` / `KDBX3_KDFS`, the ranges of the standard spin boxes; anything else sent by QML is refused or clamped. The format selector is locked when the database needs KDBX 4, as in the standard page. |
| The new password only lives in its inputs | The password and its confirmation are masked `PlainInput`s. QML passes the *items* to C++ (`passwordQuality`, `secretsMatch`, `copySecret` for the generator, `save`), which reads their `text`; the session has no password property and returns no secret. Leaving the editor clears both inputs, as the standard widget does on cancel; locking closes the page and destroys them. |
| Untouched means unchanged | Saving the database settings without touching the Security tab does not change the key or re-transform it (tested). |

Hardware keys are detected on request (`YubiKey::findValidKeysAsync()`), as the standard widget does when its
editor opens; there is a refresh button but no hot-plug listener.

**Application settings.** `QuickSettings` shows every page of the standard settings as tabs. General and
Security use the same `Config` keys and the rules of `ApplicationSettingsWidget`: inverted keys, settings
managed by the organization are shown but never written, minimize-after-unlock turns lock-on-minimize off,
auto-save after every change turns the other auto-save options on, remembered files are removed when
remembering is turned off, values are clamped to the ranges of the standard spin boxes, the tool button style
is stored as `MainWindow` reads it, the global Auto-Type shortcut is registered as by `ShortcutWidget` (a key
with at least one modifier). Changing the language or the interface asks to restart. Browser Integration
goes through `BrowserSettings` and ends with `browserService()->setEnabled()` (as `BrowserSettingsPage`),
with the same proxy check message. SSH Agent sets the overrides before enabling the agent and shows the
connection check of `AgentSettingsWidget`. KeeShare stores active import/export, quiet success and the own
certificate; *Generate* calls `KeeShareSettings::Own::generate()` and the key pair stays in C++ until saved
(QML sees only the signer and the fingerprint). Shortcuts list `ActionCollection`'s actions and keep changes
pending until Save, with the conflict question of `ShortcutSettingsPage`. Only ids from a fixed table are
written; every page uses the standard pages' strings, so their translations apply. The *Preferences* menu
item (⌘,) and *Tools → Password Generator* open the QML settings page and the QML generator window through
two hooks at the start of `MainWindow::switchToSettings()` and `togglePasswordGenerator()`
(`MainWindowChrome::openPage()`); with no unlocked database on screen, Preferences opens the standard
settings.

**Context menus.** `QuickContextMenu` mirrors `MainWindow`'s existing `QMenu`s instead of defining menus of
its own. It emits `aboutToShow` on the menu and its submenus, so `MainWindow` fills the dynamic submenus
(attributes, TOTP, tags, Auto-Type sequences) and takes its context-menu focus lock exactly as for its own
popup, then hands QML the visible actions: text, shortcut, enabled and checked state, separators collapsed as
in `QMenu`. Picking an item triggers the same `QAction` once the menu has closed, so every confirmation and
the clipboard timeout are upstream's. Locking or replacing the database closes the menu. `ModernMenu.qml`
draws it with the theme tokens (rounded card, soft shadow, quiet hover, right-aligned shortcuts).

**One engine.** All tabs share one `QQmlEngine` (reference-counted by the views, and
destroyed with the last of them, before `QApplication`), with the `theme` and the image provider registered once.
Each tab gets its own child context (`kpxc`) and an image key, so `avatar/<key>/…` and `group/<key>/…`
URLs from different databases never collide.

**Design tokens.** `QuickTheme` (context property `theme`) builds typed palettes (`theme.main`,
`theme.sidebar`, `theme.list`, `theme.details`) from `Theme::current()` and `Theme::forPanel()`, plus
radii, row heights, avatar size and fonts from `Appearance`. A change in the Appearance panel or the
application theme calls `refresh()`. QML bindings update without restyling anything.

---

## 4. Security model

These rules apply to every phase. They are enforced by code structure and checked by tests.

| Rule | How |
|---|---|
| Secrets are never QML properties, binding values, model roles, invokable return values, tooltips or accessible text | Passwords and TOTP codes are read only by `QuickBridge::secretValue()`, a plain C++ method that is neither `Q_INVOKABLE` nor a property. `SecretText` (a `QQuickPaintedItem`) calls it inside `paint()` and keeps the value only in a local string for that call. |
| Masked by default; the masked length does not reveal the real length | `SecretText` draws a fixed 10 bullets while not revealed. Its implicit width is that of the mask. |
| Reveal follows the existing settings | The reveal button exists only when *Hide passwords in the entry preview panel* is off. TOTP visibility follows *Hide TOTP in the entry preview panel*. Selecting another entry hides the password again. |
| Clipboard, timeout and clearing are upstream's | Copy buttons call `DatabaseWidget::copy*()`. The toast only mirrors `Clipboard::updateCountdown`. "Clear now" calls `Clipboard::clearCopiedText()`. |
| Locking clears the view | The bridge listens to `databaseReplaced`/`databaseUnlocked`. After a lock there is no current entry, so every property is empty and `secretValue()` returns nothing. |
| No network | QML and images come from Qt resources and an in-process image provider. No `NetworkAccessManager` is used, and the build keeps `KPXC_FEATURE_NETWORK=OFF`. |
| One interface per process | `modern-quick` is a third value of the existing interface mode, chosen once at startup with the same crash guard. |
| No database content in logs | The view logs only QML load errors (file, line, message) when the scene fails to load. Bindings never read secrets, so a runtime binding warning cannot print one. |

`testguimodernquick::testSecretsNeverExposedToQml` walks every property of every object and item in the
scene, plus the bridge, with the password masked **and revealed**, and fails if the password or the current
TOTP code appears anywhere. It also asserts that `secretValue` is not in the bridge's meta-object.

**Editing secrets (phase Q2, needs maintainer review).** In the editor the password and protected field
values must live in an input item, as they live in a `QLineEdit` in the Widgets editors. The editor keeps them
**only** there:

| Rule | How |
|---|---|
| C++ writes the value straight into the input | `QuickEntryEditor::fillPassword(item)` / `fillField(index, item)` set the item's `text` from C++. The session object has no password or value property. |
| C++ reads it back on save | `save(form)` receives the *input items* and reads their `text` in C++. QML never copies the value into another property, binding or model. |
| Masked by default, OS hints set | `echoMode: TextInput.Password` until the eye button is pressed. `inputMethodHints` include `ImhSensitiveData` and `ImhNoPredictiveText`, so macOS does not offer predictions or store the text. |
| Destroyed when editing ends | The editor is created by a `Loader`. Save, cancel, lock or database replacement deactivate it before the session is released, so the inputs are destroyed. |
| Generator and strength are upstream's | *Generate* opens `PasswordGeneratorWidget::popupGenerator()` and writes the result into the input from C++. Strength uses `PasswordHealth`. |

`testEditorSecretsOnlyInInputs` checks that the password is in the masked input and in no other property of
the bridge, the session or any other item of the scene. A dedicated C++ secret-input item (no undo history,
explicit wipe) is still an option if maintainers prefer it over `TextInput`.

---

## 5. Theming without QSS

Today's Widgets Modern UI resolves tokens into a QSS template and fights precedence rules. For example, a
widget's own sheet beats inherited ones, `background-color` on a check box changes how the base style paints
the indicator, and some upstream delegates are replaced on resize. In QML:

- **Components own their look.** `IconButton`, `TextButton`, `NavItem`, `DetailField`, `EmptyState`,
  `CopyToast` and `TotpRing` read `theme.*` directly. There is no cascade, no selector precedence and no
  native-style interaction (Qt Quick Controls *Basic* is used as a neutral base).
- **Panels get their own palette.** `theme.sidebar`, `theme.list` and `theme.details` replace the per-panel
  style sheets.
- **Next step:** turn the components into a small custom Controls style (`Button`, `TextField`,
  `CheckBox`, `ComboBox`, `ScrollBar`, `Menu`, …) so new screens get the look for free.
- **User style sheets do not apply to QML.** Themes replace them (below). The custom QSS file still works
  for the Widgets parts.

### Theme editor and theme files

The Appearance page (`AppearancePage.qml`) is a page session of the bridge like Settings: `kpxc.appearance`
(`QuickThemeEditor`), closed by *Done*, by navigation or by locking. Every change is saved through
`Appearance` and applies at once to the
Widgets and Qt Quick views. `Theme` enforces WCAG contrast for any background, so text and warnings stay
readable whatever colors are picked. The editor shows the measured ratios. The generator
(`Appearance::generatePanelColors(tint, intensity)`) builds matching light and dark backgrounds for every area
from one color. The mode tiles set the application theme through the existing *View > Theme* actions, and
area colors are edited for the mode in use.

A theme file (`.kpxctheme`) is JSON:

```json
{
  "format": "keepassxc-modern-theme", "version": 1, "name": "Ocean",
  "accent": "blue", "density": "comfortable", "corners": "round", "avatars": "initials", "secondaryLine": true,
  "light": { "topbar": "#f4f7fb", "sidebar": "#eef3f9", "list": "#ffffff", "details": "#fbfcfe", "cards": "#ffffff" },
  "dark":  { "topbar": "#141a22", "sidebar": "#18202a", "list": "#121820", "details": "#151c25", "cards": "#1c2530" }
}
```

It is **data only**: at most 64 KiB; colors must be `#rrggbb`; accent, density, corners and avatars come
from fixed lists (anything else falls back to the default); the name is one line of at most 64 characters;
unknown keys are ignored. A theme never sets or contains the custom style sheet, never contains database
data, and no QML or JavaScript is ever loaded from a file. Import and export are also in the Widgets
Appearance panel.

---

## 6. Phases

Each phase lands behind `--ui=modern-quick`, keeps a Widgets fallback and ends with tests and screenshots.
The sizes are rough relative estimates, not commitments.

| Phase | Scope | Security-sensitive? | Exit criteria | Size |
|---|---|---|---|---|
| **Q0** | Build option, `modern-quick` mode, bridge skeleton | No | Default builds unchanged; selection tests | S, **done** |
| **Q1** | Three-column view: navigation, list, details, copy, TOTP display, toast, theme | Display of secrets (handled by `SecretText`) | Shared selection, no secret reachable from QML, renders in light/dark | M, **done** |
| **Q2** | Entry and group editors in QML, including SSH agent, one-time password, passkey (metadata, remove, import), colors, properties and plugin data. Only KeeShare stays in the standard editor (same commit logic as the standard editors) | **Yes**: password input | History item on save; preserved TOTP/passkey keys; discard on lock; secrets only in the input (tested). **Secret input approach still needs maintainer review** | L, **implemented** |
| **Q3** | Theme editor and theme files; context menus, drag and drop, keyboard navigation, shared engine; password generator (popup and window). Still to do: custom Controls style, message banners | Generator UI only (algorithm unchanged) | All Modern-only screens in QML | M, **mostly done** |
| **Q4** | Unlock screen | **Yes**: authentication, key file, YubiKey, Touch ID | Explicit maintainer approval; same `DatabaseOpenWidget` logic behind a bridge | M |
| **Q5** | Top bar and tabs, search field, reports, database settings (General, custom icons, credentials, encryption), application settings (all pages). Remote Sync, Browser Integration and KeeShare database settings stay in the standard page | **Yes**: database credentials and encryption (same save logic and warnings as the standard pages); settings touch security options | Feature parity with the pages they replace; credentials round trip tested. **Needs maintainer review** | XL, **implemented** |
| **Q6** | Window shell: `QQuickWindow` instead of `QMainWindow`, native menu bar, tray, dialogs | Window capture protection, auto-type focus | Classic still available. Decide whether Widgets can be dropped from the Modern build | XL |

Classic stays the default throughout. Dropping Qt Widgets entirely is only realistic after Q6, and only if
Classic itself is also moved. That is a project decision for the maintainers, not part of this plan.

---

## 7. Dependencies and packaging

- **New Qt modules** (only with the option): `Qml`, `Quick`, `QuickControls2`, `QuickWidgets`. Qt 6.5 or newer
  is required (QML `TreeView`), checked at configure time. Homebrew Qt 6.12 provides all of them.
- **No new third-party dependencies.**
- **macOS bundle:** `cmake/KPXCMacDeployHelpers.cmake` passes `-qmldir=src/gui-modernui/quick/qml` to
  `macdeployqt` when the option is on, so the QML imports are deployed. A release bundle with the option
  has not been built yet and the size impact has not been measured.
- **Translations:** `release-tool.py i18n lupdate` now scans `.qml` files too.
- **Linux/Windows:** not built or tested yet. Distributions would need the Qt Quick packages only when they
  enable the option.

---

## 8. Testing

```sh
ninja -C build-quick
./build-quick/tests/testinterfacemode            # includes modern-quick parsing, fallback and crash guard
./build-quick/tests/gui/testguimodernquick       # Qt Quick view
KPXC_MODERNUI_SCREENSHOT_DIR=/tmp/shots ./build-quick/tests/gui/testguimodernquick testScreenshots
(cd build-quick && ctest -E "^testgui$|^testguibrowser$")
```

`testguimodernquick` covers: the scene loads with no QML errors and replaces the Widgets columns; selection is
shared both ways; a real mouse click on a QML row selects the entry; group selection is shared through the
same selection model; no secret is reachable from QML (masked and revealed); the password is masked by
default and re-masked on selection change; the toast follows the clipboard countdown; locking clears the
details; theme changes reach QML. The entry editor opens for edit and for new entries, cancel asks only when
modified, save updates the entry with a history item and keeps the TOTP settings, new entries are created
in the current group with expiry, invalid custom fields and dates are rejected, multi-line field values load, edit and save intact, secrets live only in the
masked input, and locking closes the editor. It also covers context-menu requests, persisted group expansion,
copy and move to another group, type-ahead and Home/End/Down keys, editor icon, Auto-Type, browser options,
attachments and history restore/delete, the discard prompt when the selection changes, the group editor
(edit, new, clone + cancel, empty name refused, icon applied to entries, properties and plugin data), the
one-time password (set up with custom settings in one history item, secret only in its input, invalid
Base32 refused, remove), the SSH agent (key generation, public key info, settings round trip, no settings
attachment for untouched entries; no real agent is contacted), colors and plugin data, and passkeys (kept
on save, private key not reachable from QML, removal on save), two tabs sharing one engine, theme file
round-trip and rejection of invalid or oversized files, readable contrast for generated palettes in light
and dark, and the Appearance page (opened from the sidebar, accent, theme cards and the Custom card, layout,
mode tiles, reset keeping the style sheet, closed by Done and by locking). Since Q3/Q5 it also covers the password generator (settings round
trip, generated value only in inputs), the top bar (actions, search mirroring, tabs, standalone generator
window), the reports (statistics equal `DatabaseStats`, no password in any row, exclude/include, edit opens
the QML editor, navigation and locking close the page), the database settings (every General field saved,
history truncation, recycle bin question, icon purge and in-use deletion; credentials changed and the file
reopened with the new password and key file while the old password fails, not-matching / weak / minimum
quality / no password / no key / missing key file all refused without touching the key, the password in no
QML property; encryption changed to ChaCha20 and Argon2id and reopened, the AES-KDF rounds warning cancelled
and accepted, basic mode storing the decryption time) and the application settings (same keys, inverted values stored as booleans, ranges clamped, unknown
ids ignored, minimize/lock rule, remembered databases removed, cancel keeps everything; the other pages:
fonts, saving method, copy behavior, toolbar style, Auto-Type delays, browser options, KeeShare options and
certificate, shortcut changes and discarded conflicts, shortcut capture rules), and the context
menus (no `QMenu` popup, same actions and shortcuts, dynamic submenus filled, separators collapsed, picking
triggers the `QAction`, locking closes the menu).

Results on this machine (macOS, Apple Silicon, Qt 6.12): `testguimodernquick` 51/51 and `ctest` 48/48 with
the option on (excluding `testgui`/`testguibrowser`, as in the main guide). The default build (option off)
still builds and passes `testinterfacemode` and `testguimodernui`.

---

## 9. Risks and open questions

- **Secret input in QML (Q2).** The editor uses a masked `TextInput` filled and read from C++ (section 4). Is
  that acceptable to maintainers, or do they want a dedicated C++ input item, or Widgets password fields
  inside the QML scene?
- **Accessibility.** Qt Quick accessibility on macOS is good but different from Widgets. Every screen needs a
  VoiceOver pass before it replaces a Widgets screen.
- **Rendering backend.** `QQuickWidget` renders through an offscreen RHI target. It works on Apple Silicon
  (Metal) here. Software rendering fallback and remote-desktop setups need checking.
- **Screen capture protection.** The window-level protection is unchanged in Q1 (same `QMainWindow`). Q6 must
  carry it over to a `QQuickWindow`.
- **Two Modern implementations during the transition.** Both use the same tokens and bridge-style models, but
  the Widgets Modern UI should be frozen once a surface has a reviewed QML replacement.
- **Translations.** QML strings use `qsTr()`. `release-tool.py` now passes `.qml` to `lupdate`.

---

## 10. What the Qt Quick phases change in existing files

All Qt Quick code lives in `src/gui-modernui/quick/` (C++) and `src/gui-modernui/quick/qml/` (QML). Changes
outside it:

| File | Change |
|---|---|
| `CMakeLists.txt` | `KPXC_FEATURE_MODERNUI_QUICK` option (OFF), feature summary line, `find_package` of the Qt Quick modules when ON |
| `src/config-keepassx.h.in` | `#cmakedefine KPXC_FEATURE_MODERNUI_QUICK` |
| `src/CMakeLists.txt` | `target_link_libraries(keepassxc_gui ${modernui_LIBRARIES})` (empty unless ON) |
| `src/gui/DatabaseWidget.cpp`, `src/gui/MainWindow.cpp` | Existing Modern hooks test `ModernUI::isModern(currentMode())` instead of `== Modern` |
| `src/gui/MainWindow.cpp` | Start of `switchToSettings()` and `togglePasswordGenerator()`: `MainWindowChrome::openPage()` (Qt Quick only) |
| `src/main.cpp` | `--ui` help and error text mention `modern-quick` |
| `tests/gui/CMakeLists.txt` | `testguimodernquick` target when ON |
| `cmake/KPXCMacDeployHelpers.cmake` | `-qmldir` for `macdeployqt` when ON |
| `release-tool.py` | `lupdate` also scans `.qml` |

Inside the Modern UI: `InterfaceMode` gains `ModernQuick` (`"modern-quick"`, only valid when built in),
`isModern()` and `isQuickAvailable()`; the interface selector lists it when available; `DatabaseView` hosts
the Qt Quick view, sends edit/new to the QML editor in that mode and forwards theme changes. `Appearance`
gains theme files and the palette generator, `Theme` gains `contrastRatio()`, `ThemeFiles` adds the
import/export dialogs, and the Widgets Appearance panel gets *Import Theme…* / *Export Theme…*.
