<p align="center">
  <img src="docs/banner.png" alt="Inkling" width="100%">
</p>

> **Looking for the app?** Download it from **[Amariless/Inkling](https://github.com/Amariless/Inkling/releases/latest)**. This repository holds the source code.

<p>
  <img src="https://img.shields.io/badge/license-MIT-4f7cff" alt="MIT license">
  <img src="https://img.shields.io/badge/C++-20-3d444d" alt="C++20">
  <img src="https://img.shields.io/badge/Qt-6_Widgets-3d444d" alt="Qt 6 Widgets">
  <img src="https://img.shields.io/badge/CMake-3.21+-3d444d" alt="CMake">
</p>

Inkling is a native notepad with tabs and Markdown formatting as you type. Files of code open with their colours, line numbers, indentation and suggestions. It is written in C++20 with Qt 6 Widgets, with no WebView, and runs on Windows 10/11 and Linux (X11 and Wayland), on x86-64 and ARM64.

## How it works

```mermaid
flowchart LR
  E["Editors · editor.*<br/>RichEditor (QTextEdit)<br/>PlainEditor (QPlainTextEdit)"]
  M["Markdown codec · mdcodec.*<br/>one file line = one block"]
  D["Document · document.*<br/>file, encoding, line endings"]
  S["Session · session.*<br/>atomic writer thread,<br/>closed tabs, history"]
  E <--> M
  M <--> D
  D --> S
```

| File | What it does |
|---|---|
| `src/mdcodec.*` | Markdown ↔ `QTextDocument`, one block per line of the file, no external dependencies |
| `src/textops.*` | Formatting, lists, conversions as you type, line operations |
| `src/syntax.*`, `src/languages.inc` | Syntax highlighting: one table row per language and the scanners that read it |
| `src/codeedit.*` | Indentation, bracket pairs, comments and suggestions for files of code |
| `src/members.*` | What goes after a dot: the methods and fields, found out from the text; `members.inc` has those of each language |
| `src/editor.*` | `RichEditor` (QTextEdit) and `PlainEditor` (QPlainTextEdit, lazy layout for huge files) |
| `src/document.*` | One note: text, file, encoding and line endings |
| `src/images.*` | Loading note images (relative paths, web, scaling) and saving pasted ones |
| `src/session.*` | Atomic writer on its own thread, session, closed tabs and version history |
| `src/updates.*` | Update check and in-place update for the Windows installer, AppImage, `.deb` and `.rpm` |
| `src/app.*` | Windows, documents, single instance, file watching and themes |
| `src/mainwindow.*`, `header.*`, `tabbar.*` | Frameless window, title bar and detachable tabs |
| `src/winframe.*` | Native frame integration on Windows (Snap, shadow, rounded corners) |

## Build it

### Linux

You need Qt 6.4 or newer (`qt6-base`), CMake 3.21 or newer and a C++20 compiler. Hunspell is optional, for spell checking.

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/inkling
sudo cmake --install build     # optional: launcher, icon and .txt/.md association
```

Packages:

- **AppImage:** `packaging/linux/build-appimage.sh` (build it on the oldest system you want to support; `packaging/linux/container-deps.sh` prepares an `ubuntu:22.04` container).
- **.deb and .rpm:** build on the oldest target, then `cd build && cpack -G DEB` (or `-G RPM`).
- **Arch:** `cd packaging/linux && makepkg -si`. **Flatpak:** `packaging/flatpak/`. **AUR** and **winget** manifests are in `packaging/aur/` and `packaging/winget/`.

### Windows 10/11

You need Qt 6.5 or newer for MSVC, Visual Studio 2022 Build Tools, CMake and Ninja. From an *x64 Native Tools PowerShell*:

```powershell
.\packaging\windows\build-windows.ps1 -QtDir C:\Qt\6.12.1\msvc2022_64
```

The result is a portable folder in `dist\Inkling`, and with Inno Setup also the installer. Add `-Arch arm64` (and `-QtHostDir`) for Windows on ARM.

### Tests

```bash
cmake -S . -B build -DINKLING_TESTS=ON && cmake --build build
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
```

## Project layout

```
src/              application code (see the table above)
  i18n/           translations, one .inc file per language, and TEMPLATE.inc
resources/        icons and bundled assets
packaging/        linux, windows, flatpak, aur, winget
tests/            test data
tools/            translation helpers (check_translations.py, add_translations.py)
```

## Translate Inkling

No C++ needed. Copy `src/i18n/TEMPLATE.inc` with the language code (for example `nl.inc`), fill in the empty quotes on the right and add three lines to `src/i18n.cpp`; the steps are at the top of the template. Anything left empty shows in English. `python3 tools/check_translations.py` lists what is missing.

## Known limits

- On Wayland, apps cannot place their windows, so a tab dragged out opens where the compositor decides.
- Formulas and Mermaid diagrams are kept and highlighted but not drawn, since that would need a web engine. Exporting with Pandoc converts formulas.
- Line numbers exist only in plain text mode and in files of code.
- Suggestions in code come from the text alone: the words of the language, the names in the file and, after a dot, the methods and fields of what is before it (classes of the file and of the files it imports, and the usual types of each language). There is no language server, so of other libraries only what the file already uses is offered.

## License

MIT, see [LICENSE](LICENSE). You can use, change and share the code as long as the copyright notice stays.

Inkling links dynamically with **Qt 6** (LGPL v3), shipped unmodified as separate libraries that can be replaced, and optionally **Hunspell** (GPL/LGPL/MPL). **Pandoc** (GPL) is only run as an external program if installed. The spell-check dictionaries bundled in the AppImage and Windows builds come from LibreOffice and keep their own licenses. The app icon is by [Smashicons](https://www.flaticon.com/authors/smashicons) on Flaticon, used under the Flaticon license, and is not covered by the MIT license.
