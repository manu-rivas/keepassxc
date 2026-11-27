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
10. [What phase Q1 changes in existing files](#10-what-phase-q1-changes-in-existing-files)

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

# Throwaway config; opens the Qt Quick view for this launch only
build-quick/src/KeePassXC.app/Contents/MacOS/KeePassXC \
  --config /tmp/kpxc-dev/keepassxc.ini --localconfig /tmp/kpxc-dev/keepassxc-local.ini \
  --ui=modern-quick tests/data/ModernUIDemo.kdbx
```

It can also be chosen in *Settings → General → Interface style → Modern, Qt Quick (experimental)*. That
entry exists only in builds with the option. A stored `modern-quick` preference read by a build without it
falls back to Classic.

What works in phase Q1: sidebar (database name, lock, All Entries, reports, group tree, tags and saved
searches, settings), entry list (avatars, secondary line, TOTP/attachment badges, hover copy, keyboard
navigation, empty states), entry details (username, masked password with optional reveal, URL, live TOTP
with countdown ring, notes, tags, metadata, expiry warning), copy toast with "Clear now", light/dark,
accent, density, corners and per-panel colors from the Appearance panel. Editing opens the standard entry
editor.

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
That is the runtime fallback. The unlock page, the editors, reports and settings stay Widgets pages of the
same `DatabaseWidget` stack.

**One contract.** `QuickBridge` is the only object QML talks to:

| Exposed to QML | What it is |
|---|---|
| `entryModel` | `QuickEntryModel`: an identity proxy over the hidden Classic `EntryView` model. Roles: `title`, `username`, `url`, `secondary`, `avatar`, `expired`, `hasTotp`, `hasAttachments`. The password column, notes and attribute values are not mapped. |
| `groupModel`, `groupSelectionModel` | The existing `GroupModel` and the Classic `GroupView`'s selection model, used directly by a QML `TreeView`, so selecting a group in QML is selecting it in KeePassXC. |
| `tagModel` | The existing `TagModel`. |
| Selected-entry properties | Title, username, URL, notes (empty when *Hide notes* is set), tags, expiry, modification time, attachment count, `entryHasPassword`, `entryHasTotp`, `totpPeriod`. |
| Invokable requests | `selectEntry`, `editEntry`, `copyUsername`, `copyPassword`, `copyUrl`, `copyTotp`, `openUrl`, `newEntry`, `newGroup`, `lock`, `showAllEntries`, `clearSearch`, `activateTag`, `openReports`, `openDatabaseSettings`, `openAppearance`, `openSettings`, `clearClipboard`. Each one calls the existing `DatabaseWidget` slot or `QAction`, so confirmations, clipboard timeout, auto-save and locking are upstream's. |
| `clipboardCountdown(percentage, message)` | Relay of `Clipboard::updateCountdown` (status text only). |

**Selection is shared, not copied.** The QML list's `currentIndex` is bound to `kpxc.currentRow`, which reads
the Classic `EntryView`'s current entry. Clicking calls `selectEntry(row)`, which sets the `EntryView`'s
current entry. Toolbar actions, shortcuts, auto-type and browser integration therefore keep working on the
same selection.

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

**What a later phase must decide (not done yet).** Editing a password in QML means a `TextInput` holds the
value, like `QLineEdit` does today. The plan is a dedicated C++ item for secret input (masked, no
`text` binding, no undo history, cleared on lock, committed through one bridge call on save). It still
needs maintainer review before it is written (phase Q2).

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
- **Next step (Q3):** turn the components into a small custom Controls style (`Button`, `TextField`,
  `CheckBox`, `ComboBox`, `ScrollBar`, `Menu`, …) so new screens get the look for free.
- **User style sheets do not apply to QML.** The Appearance panel's custom QSS file would be replaced by an
  optional token override file (colors, radii, density) with the same local-file and size limits.

---

## 6. Phases

Each phase lands behind `--ui=modern-quick`, keeps a Widgets fallback and ends with tests and screenshots.
The sizes are rough relative estimates, not commitments.

| Phase | Scope | Security-sensitive? | Exit criteria | Size |
|---|---|---|---|---|
| **Q0** | Build option, `modern-quick` mode, bridge skeleton | No | Default builds unchanged; selection tests | S, **done** |
| **Q1** | Three-column view: navigation, list, details, copy, TOTP display, toast, theme | Display of secrets (handled by `SecretText`) | Shared selection, no secret reachable from QML, renders in light/dark | M, **done** |
| **Q2** | Entry editor in QML: General, Fields, Attachments, Icon (same commit logic as the Widgets Modern editor) | **Yes**: password input | Secret input item reviewed; history item on save; preserved TOTP/passkey keys; discard on lock | L |
| **Q3** | Custom Controls style; generator popup, Appearance panel, message banners | Generator UI only (algorithm unchanged) | All Modern-only screens in QML | M |
| **Q4** | Unlock screen | **Yes**: authentication, key file, YubiKey, Touch ID | Explicit maintainer approval; same `DatabaseOpenWidget` logic behind a bridge | M |
| **Q5** | Top bar and tabs, search field, settings, database settings, reports | Settings pages touch security options | Feature parity with the pages they replace | XL |
| **Q6** | Window shell: `QQuickWindow` instead of `QMainWindow`, native menu bar, tray, dialogs | Window capture protection, auto-type focus | Classic still available. Decide whether Widgets can be dropped from the Modern build | XL |

Classic stays the default throughout. Dropping Qt Widgets entirely is only realistic after Q6, and only if
Classic itself is also moved. That is a project decision for the maintainers, not part of this plan.

---

## 7. Dependencies and packaging

- **New Qt modules** (only with the option): `Qml`, `Quick`, `QuickControls2`, `QuickWidgets`. Qt 6.5 or newer
  is required (QML `TreeView`), checked at configure time. Homebrew Qt 6.12 provides all of them.
- **No new third-party dependencies.**
- **macOS bundle:** `macdeployqt` must be given `-qmldir=src/gui-modernui/quick/qml` so the QML imports are
  deployed. `utils/modernui/build-macos.sh` does not do this yet. The bundle size impact has not been
  measured.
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
details; theme changes reach QML.

Results on this machine (macOS, Apple Silicon, Qt 6.12): `testguimodernquick` 12/12, `testinterfacemode`
13/13, and `ctest` 48/48 with the option on (excluding `testgui`/`testguibrowser`, as in the main guide).
The default build (option off) still builds and passes `testinterfacemode` and `testguimodernui`.

---

## 9. Risks and open questions

- **Secret input in QML (Q2).** Is a dedicated C++ input item acceptable to maintainers, or should password
  fields stay Widgets inside a QML scene?
- **Accessibility.** Qt Quick accessibility on macOS is good but different from Widgets. Every screen needs a
  VoiceOver pass before it replaces a Widgets screen.
- **Rendering backend.** `QQuickWidget` renders through an offscreen RHI target. It works on Apple Silicon
  (Metal) here. Software rendering fallback and remote-desktop setups need checking.
- **Screen capture protection.** The window-level protection is unchanged in Q1 (same `QMainWindow`). Q6 must
  carry it over to a `QQuickWindow`.
- **Two Modern implementations during the transition.** Both use the same tokens and bridge-style models, but
  the Widgets Modern UI should be frozen once a surface has a reviewed QML replacement.
- **Translations.** QML strings use `qsTr()`; `lupdate` must be run on `src/gui-modernui/quick/qml` as well.

---

## 10. What phase Q1 changes in existing files

All Qt Quick code lives in `src/gui-modernui/quick/` (C++) and `src/gui-modernui/quick/qml/` (QML). Changes
outside it:

| File | Change |
|---|---|
| `CMakeLists.txt` | `KPXC_FEATURE_MODERNUI_QUICK` option (OFF), feature summary line, `find_package` of the Qt Quick modules when ON |
| `src/config-keepassx.h.in` | `#cmakedefine KPXC_FEATURE_MODERNUI_QUICK` |
| `src/CMakeLists.txt` | `target_link_libraries(keepassxc_gui ${modernui_LIBRARIES})` (empty unless ON) |
| `src/gui/DatabaseWidget.cpp`, `src/gui/MainWindow.cpp` | Existing Modern hooks test `ModernUI::isModern(currentMode())` instead of `== Modern` |
| `src/main.cpp` | `--ui` help and error text mention `modern-quick` |
| `tests/gui/CMakeLists.txt` | `testguimodernquick` target when ON |

Inside the Modern UI: `InterfaceMode` gains `ModernQuick` (`"modern-quick"`, only valid when built in),
`isModern()` and `isQuickAvailable()`; the interface selector lists it when available; `DatabaseView` hosts
the Qt Quick view, uses the standard editor in that mode and forwards theme changes.
