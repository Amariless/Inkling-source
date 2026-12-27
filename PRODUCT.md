# Product

<!-- impeccable:product-schema 1 -->

## Platform

desktop

Native desktop app for Windows 10/11 and Linux (X11 and Wayland; KDE, GNOME and others), on x86-64 and ARM64. Built with C++20 and Qt 6 Widgets: no web view, no HTML. Impeccable's web and mobile checks don't apply directly; judge it against desktop conventions (Windows and KDE/GNOME), keyboard use and screen readers (UI Automation on Windows, AT-SPI on Linux).

## Users

Inkling serves four groups, and none of them may be lost to serve another:

- **Everyday quick notes.** People who would otherwise open Notepad, Kate or TextEdit to jot a list, a phone number or a draft. They open it, type, and close it without thinking about files.
- **Long-form writing in Markdown.** Students, writers and bloggers drafting long texts. They use focused writing, the version history, word counts and export (PDF, HTML, Pandoc).
- **Technical users.** Developers and power users: code blocks, several cursors, huge files, regular expressions, notes from Obsidian, Jekyll or Pandoc.
- **Non-technical people.** People who don't know what Markdown is. The formatting has to appear by itself as they type, and nothing on screen should require knowing the syntax.

The common scene: a window that is always open on the desktop, many tabs, short visits several times a day, plus occasional long writing sessions.

## Product Purpose

A tabbed notepad that opens instantly, shows Markdown formatting as you type and never loses what you write. Every note is saved as you type, whether or not it has been saved as a file; closing the app, logging out or a crash brings everything back exactly as it was. Success means people trust it enough to stop thinking about saving.

## Positioning

What a neighbouring app can't honestly claim all at once:

- Native and light: a single small Qt binary that opens before you can blink, where most Markdown editors are Electron apps.
- Nothing is ever lost: continuous saving of unsaved notes, the whole session restored, and a version history per note.
- Plain files: notes are ordinary `.md` and `.txt` that any program opens, with no vault, database or proprietary format, and notes from Obsidian, Jekyll and Pandoc survive untouched.
- Formatting as you type, without a split preview pane.

## Operating Context

- Lives next to the file manager: opening a `.txt` or `.md` from it adds a tab to the window already open.
- Used alongside Obsidian, VS Code, Pandoc, browsers and office suites; text moves between them by copy and paste and by plain files.
- Six interface languages (English, Spanish, Portuguese, French, German, Italian) with spell checking in the same six; right-to-left text must work in the editor.
- Distribution: Windows installer and portable zip (x64 and ARM64), AppImage (x86-64 and ARM64), .deb, .rpm, Flatpak, AUR. Updates through GitHub releases.

## Capabilities and Constraints

- **Files of code** open as code by themselves, by their name or how they start: colours, line numbers, automatic indentation, closing brackets and quotes, matching brackets, commenting lines and simple suggestions (the language's words, the names already in the file and, after a dot, the methods and fields of what is before it). Always plain text. It does not run, debug or analyse code, and has no projects or terminal.
- **Editing:** rich Markdown editor and plain-text editor; tabs that tear off into windows; split view; find and replace; command palette; outline; several cursors; tables; code blocks with highlighting for 171 languages; images; spell checking.
- **Safety net:** autosave, session restore, reopen closed tabs, version history with a line diff, external change detection.
- **Appearance:** ten colour themes (Light, Dark, Paper, Solarized, Mint, Nord, Dusk, Midnight, and High contrast light and dark), following the system (including its high-contrast setting) or fixed, with an optional accent colour; focus mode, focused writing (dimming, typewriter scrolling).
- **Constraints:**
  - Speed comes first. No animation, effect or feature may slow startup or typing.
  - Native widgets: Qt Widgets with a generated style sheet over Fusion. No web technology.
  - Files on disk are the user's: Markdown is written back in a form other tools read, and unknown syntax is preserved.
  - Math and Mermaid are kept as text, not rendered (a known, accepted limit).
- **Terminology:** "note" (any open document), "tab", "window", "version history", "focused writing", "split view".

## Brand Commitments

- Name: **Inkling**. Icon: the pink-and-violet notepad in `resources/icons/` (`inkling-*.png`, `inkling.svg`).
- Voice: plain, warm, short sentences; says what happens and what to do, never blames the user; no jargon in the interface (say "formatted text" rather than "rich text", "plain text" rather than "UTF-8 without BOM" unless the user asks).
- Free software under the MIT license; public downloads and source at `Amariless/Inkling`.

## Evidence on Hand

- Screenshot for the public README: `docs/screenshot.png` in the public repository.
- No testimonials, user counts, reviews or press exist. Don't invent any.
- Startup and large-file timings come from the `--bench` mode; quote them only as measured.

## Product Principles

1. **Trust before features.** Never risk the user's text; a feature that could lose or corrupt a note doesn't ship.
2. **Fast is a feature.** Startup and typing latency are the product. Every addition pays its own weight.
3. **Plain by default, powerful on demand.** A non-technical person sees a notepad; power features wait behind shortcuts, menus and the palette.
4. **Belong to the desktop.** Behave like the system's own apps: native shortcuts, file manager integration, system theme and accent, screen readers.
5. **The text is the interface.** Chrome recedes so the writing leads.

## Accessibility & Inclusion

- Full keyboard use: every action has a menu entry or shortcut, and shortcuts can be changed.
- Screen readers: every control, including icon-only buttons, has an accessible name.
- Readable in every theme: text and controls must keep contrast in all ten themes, light and dark; the two high-contrast themes keep secondary text at 7:1 and follow the desktop's high-contrast setting.
- Interface font size is adjustable; the editor font, size and line spacing are the user's choice.
- Right-to-left text is supported in the editor.
