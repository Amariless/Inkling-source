---
name: Inkling
description: A fast, tabbed notepad that formats Markdown as you type and never loses what you write.
colors:
  light-chrome: "#f3f3f5"
  light-page: "#ffffff"
  light-surface: "#fbfbfc"
  light-ink: "#1d1d1f"
  light-pencil: "#6e6e73"
  light-rule: "#e2e2e6"
  light-accent: "#2f6fed"
  dark-chrome: "#1c1c1e"
  dark-page: "#252528"
  dark-surface: "#2c2c30"
  dark-ink: "#e8e8ea"
  dark-pencil: "#9a9aa0"
  dark-rule: "#36363b"
  dark-accent: "#5b8cff"
  find-match: "#f5c22e"
  find-current: "#ff8c1a"
  close-red: "#e81123"
typography:
  body:
    fontFamily: "system sans-serif (Segoe UI on Windows; Noto Sans, Cantarell or the desktop font on Linux)"
    fontSize: "11.5pt"
    fontWeight: 400
    lineHeight: 1.3
  heading-1:
    fontFamily: "system sans-serif"
    fontSize: "23pt"
    fontWeight: 700
  heading-2:
    fontFamily: "system sans-serif"
    fontSize: "17.25pt"
    fontWeight: 700
  heading-3:
    fontFamily: "system sans-serif"
    fontSize: "13.8pt"
    fontWeight: 700
  code:
    fontFamily: "system monospace (Consolas, Cascadia Mono, DejaVu Sans Mono, Noto Sans Mono)"
    fontSize: "11.5pt"
    lineHeight: 1.15
  ui:
    fontFamily: "system UI font"
    fontSize: "system size (adjustable in Preferences)"
rounded:
  hairline: "2px"
  tab-control: "4px"
  item: "5px"
  control: "6px"
  panel: "8px"
  menu: "9px"
  floating: "10px"
  pill: "11px"
spacing:
  xs: "3px"
  sm: "4px"
  md: "8px"
  lg: "14px"
  column: "900px"
components:
  button:
    backgroundColor: "{colors.light-surface}"
    textColor: "{colors.light-ink}"
    rounded: "{rounded.control}"
    padding: "5px 14px"
  button-default:
    backgroundColor: "{colors.light-accent}"
    textColor: "{colors.light-page}"
    rounded: "{rounded.control}"
    padding: "5px 14px"
  tool-button:
    textColor: "{colors.light-ink}"
    rounded: "{rounded.control}"
    padding: "4px"
  field:
    backgroundColor: "{colors.light-page}"
    textColor: "{colors.light-ink}"
    rounded: "{rounded.control}"
    padding: "4px 8px"
  menu:
    backgroundColor: "{colors.light-surface}"
    textColor: "{colors.light-ink}"
    rounded: "{rounded.menu}"
    padding: "5px"
  floating-bar:
    backgroundColor: "{colors.light-surface}"
    rounded: "{rounded.floating}"
  tab:
    backgroundColor: "{colors.light-page}"
    textColor: "{colors.light-ink}"
    height: "38px"
  status-bar:
    backgroundColor: "{colors.light-chrome}"
    textColor: "{colors.light-pencil}"
    height: "28px"
  update-notice:
    textColor: "{colors.light-accent}"
    rounded: "{rounded.pill}"
    padding: "3px 9px"
---

# Design System: Inkling

## Overview

**Creative North Star: "The Quiet Notebook"**

Inkling is a notebook that gets out of the way. The page is the brightest (or, in dark themes, the deepest) surface on screen and the words on it are the only thing at full strength; everything around the page (title row, tabs, format bar, status bar) is a step quieter in tone and a step lower in contrast. Tools appear when they're called (find bar, command palette, menus) and leave no trace when dismissed. Nothing moves unless the user moved it.

The look is a native desktop app, not a web page: system fonts, system accent if the user wants it, Fusion widgets restyled by one generated style sheet, flat surfaces separated by tone and hairlines rather than shadows. Personality lives in the themes, in generous reading margins and in small, exact details (the quote bar, the rounded inline-code chip, the slim scroll bar that widens under the pointer), never in decoration.

Rejected: Electron-style "web app in a frame" chrome, gradients and glass, drop shadows on everything, toolbars full of colour, animated flourishes, any element that competes with the text.

**Key Characteristics:**
- The page leads; chrome is one tonal step away from it and recedes.
- Flat surfaces, tonal layering and 1px hairlines; no decorative shadows.
- One accent per theme, used sparingly: the default button, focus, links, the quote bar, selection tint.
- System fonts throughout; the user chooses the writing font, size and line spacing.
- Every colour comes from the theme, so every rule holds in every theme.

## Colors

Each theme is seven colours (chrome, page, surface, ink, pencil, rule, accent); everything else is mixed from them at run time, so a theme is complete the moment those seven are chosen.

### Primary
- **Accent** (Light #2f6fed, Dark #5b8cff; one per theme, or the system's, or the user's): default buttons, focus borders, the update notice, the quote bar at 55% opacity, the selection tint (mixed 26% into the page in light themes, 38% in dark), the slider handle. Wherever it carries text it goes through the readability check first.

### Neutral
- **Page** (Light #ffffff, Dark #252528): the editor, the active tab, input fields, lists. The calmest and highest-contrast surface.
- **Chrome** (Light #f3f3f5, Dark #1c1c1e): title and tab row, status bar, the preferences sidebar. One step away from the page.
- **Surface** (Light #fbfbfc, Dark #2c2c30): menus, dialogs, floating bars, tooltips, buttons.
- **Ink** (Light #1d1d1f, Dark #e8e8ea): body text and icons.
- **Pencil** (Light #6e6e73, Dark #9a9aa0): secondary text: status bar, hints, placeholders, group titles, disabled text.
- **Rule** (Light #e2e2e6, Dark #36363b): hairline borders and separators.

### The themes
| Theme | Chrome | Page | Surface | Ink | Pencil | Rule | Accent |
|---|---|---|---|---|---|---|---|
| Light | #f3f3f5 | #ffffff | #fbfbfc | #1d1d1f | #6e6e73 | #e2e2e6 | #2f6fed |
| Dark | #1c1c1e | #252528 | #2c2c30 | #e8e8ea | #9a9aa0 | #36363b | #5b8cff |
| Paper | #ece4d4 | #f8f3e8 | #f6f0e3 | #3b3226 | #6b5e4b | #dcd1bc | #b8652a |
| Solarized | #eee8d5 | #fdf6e3 | #f7f0dc | #4b5d63 | #57696d | #e0d9c3 | #268bd2 |
| Mint | #e8f1ed | #f8fcfa | #f2f8f5 | #1f2d27 | #55695f | #d3e3db | #15936b |
| Nord | #2a303b | #323946 | #3a4250 | #e5e9f0 | #a7b1c2 | #434c5e | #88c0d0 |
| Dusk | #191724 | #1f1d2e | #26233a | #e0def4 | #908caa | #393552 | #c4a7e7 |
| Midnight | #000000 | #0b0b0d | #151518 | #d6d6da | #8a8a92 | #232328 | #7aa2f7 |
| High contrast light | #ffffff | #ffffff | #f6f6f6 | #000000 | #2b2b2b | #4a4a4a | #0039b5 |
| High contrast dark | #000000 | #000000 | #101010 | #ffffff | #d8d8d8 | #bdbdbd | #ffd400 |

The two high-contrast themes are what "Automatic" becomes when the desktop asks for high contrast. They ignore a chosen accent colour and keep secondary text at 7:1.

Derived colours (never hard-coded): hover (ink-side overlay, 6% black in light themes, 8% white in dark), current line (3%/3.5%), code-block background (ink mixed 4%/7% into the page), inline-code chip (7.5%/12%), banner (accent 12% into the page), scroll handle (ink at 22%, 40% on hover). Find matches use a fixed yellow (#f5c22e at 45%/35%) and the current match orange (#ff8c1a at 75%/70%), the one place a colour is shared by all themes because users recognise it from every other app.

### Named Rules
**The Readable Ink Rule.** Text drawn in a coloured ink (links, inline code, math, wiki links, accent text, text on the default button) is checked against what it sits on and nudged in lightness until it reaches 4.5:1. The theme's hue stays; its strength adapts. Pencil text meets 4.5:1 on chrome, page and surface in every theme.

**The One Accent Rule.** A screen has one accent. It marks the default action, focus and links, and nothing decorative.

## Typography

**Body font:** the desktop's sans-serif unless the user picks another (Preferences ▸ Editor). **Code font:** the desktop's monospace unless the user picks one. **Interface font:** the system UI font at the system size, adjustable in Preferences ▸ Appearance.

The writing font is the user's. Inkling sets size, weight and spacing relationships, never a typeface.

### Hierarchy
- **Heading 1** (bold, 2× body, 14px above, 4px below): the note's title.
- **Heading 2** (bold, 1.5× body, 12px above): sections.
- **Headings 3–4** (bold, 1.2× body, 10px/8px above): subsections.
- **Headings 5–6** (semibold, 1× body, 6px above): run-in labels.
- **Body** (regular, 11.5pt default, 130% line height, adjustable): the text.
- **Code** (monospace, body size, 115% line height in blocks): code blocks and inline code.
- **Interface** (system size): menus, dialogs, status bar.

**The Reader's Column Rule.** Text sits in a centred column no wider than 900px (adjustable, can be turned off), so lines stay readable on wide screens.

## Layout

- **Window:** title row with menu bar, tab row (40px, tabs 38px tall, at least 110px wide; past that the strip scrolls), format bar (38px, optional), the page, status bar (28px, optional). Outline panel on the right when shown; split view places two pages side by side with a hairline handle.
- **Page:** centred reading column (default 900px); when narrower than the window allows, the column fills the page with a small margin.
- **Dialogs:** preferences with a left navigation list on chrome and a scrolling form on surface; forms align labels left and controls on a shared column.
- **Rhythm:** a 4px base (3, 4, 8, 14px): controls pad 4–8px, buttons 5px × 14px, menus 5px outside and 6px × 26px per item, bars 12–14px from the window edge.

## Elevation & Depth

Flat. Depth comes from tone (page vs chrome vs surface) and 1px rules, not from shadows. Floating elements (menus, the find bar, the command palette, tooltips) are a surface tone with a rule border and a larger radius; the platform may add its own window shadow to popups, and Inkling adds none of its own.

**The No-Shadow Rule.** Inkling never draws a drop shadow, glow or blur. If something needs to stand out, it moves one tonal step or gains a rule.

## Shapes

Gently rounded, never pill-shaped except for the update notice. Radii grow with the size of the element: scroll handle 2px (4px on hover), small tab-row buttons 4px, list items 5px, controls and buttons 6px, lists and group boxes 8px, menus 9px, floating bars 10px, the update notice 11px (a pill). The page itself has no corners; it fills the window.

## Components

**Buttons.** Quiet by default: surface fill, ink text, rule border, 6px corners, 5px × 14px padding. Hover takes the hover overlay, pressed takes the rule colour. The default button of a dialog is the only filled one: accent fill with readable text. A destructive choice in a confirmation dialog is coloured red text on a plain button, never a red fill.

**Checkboxes and radio buttons.** Native indicators in the theme's colours, 8px between indicator and label; keyboard focus puts the selection tint (accent mixed into the surface) behind the whole control, 5px corners.

**Tool buttons** (format bar, find bar, tab row): no fill or border at rest, the hover overlay on hover, the rule colour when pressed or checked, icon-only with a tooltip that names the action and its shortcut; that tooltip is also their accessible name.

**Fields** (text, spin boxes, combo boxes, shortcut editors): page fill, rule border, 6px corners, 4px × 8px padding; the border turns accent on focus. Spin boxes hide their arrows.

**Menus and the command palette.** Surface fill, rule border, 9–10px corners, 5px padding, items with 6px corners and the hover overlay when highlighted; shortcuts aligned right.

**Tabs.** Painted by Inkling: the active tab takes the page colour so it joins the page below it, inactive tabs sit on chrome. Unsaved tabs show a dot where the close button goes; pinned tabs shrink to their name.

**Find bar.** A floating surface panel at the top right of the page, 10px corners: search field, match count, case, whole-word and regex toggles, previous, next, close; a second row for replace.

**Status bar.** Chrome, pencil text in borderless buttons that brighten to ink on hover: cursor position, counts, mode, encoding, line endings, zoom.

**Quote bar** (signature). A 3px accent bar at 55% opacity, on the side the quote starts from (right for right-to-left text).

**Code block** (signature). Page-mixed background, rule-mixed border, rounded corners, the language name in pencil at the top right with a copy button.

**Inline code chip** (signature). A rounded background (ink mixed 7.5%/12% into the page) behind monospace text in the theme's code ink (a red, made readable on the chip).

**Code highlighting.** One palette for light themes and one for dark, each colour made readable on the theme's code-block background.

**Links.** The theme's accent, made readable on the page and the chrome, underlined; wiki links and footnotes the same, math in a violet ink. Coloured by the editor, never stored in the note.

**Banner.** A full-width strip under the format bar, accent mixed 12% into the page, for notices about the open note (changed on disk, storage problems).

**Update notice.** A pill in the title row: accent-coloured text and border, semibold.

## Do's and Don'ts

### Do:
- **Do** take every colour from the active theme (or mix it from the theme's seven), so the rule holds in every theme.
- **Do** check any coloured text against its background (4.5:1) and adjust lightness, not hue.
- **Do** give every icon-only control a tooltip that names the action; it doubles as the accessible name.
- **Do** keep keyboard focus visible on every focusable control: an accent border on buttons and fields, the selection tint behind checkboxes and radio buttons.
- **Do** keep motion short (140–180ms, ease-out) and only for things the user moved: the scroll bar widening, the tab strip scrolling. With the desktop's animations turned off, they jump.
- **Do** follow the platform: system fonts, system accent when chosen, native dialogs for files, Windows-red hover on the window's close button.

### Don't:
- **Don't** hard-code a colour in a widget or a document format; the one exception is the find highlight.
- **Don't** add drop shadows, gradients, glows or blur.
- **Don't** fill buttons with the accent other than the dialog's default button.
- **Don't** put more than one accent-coloured element in a toolbar.
- **Don't** animate anything on startup or while typing.
- **Don't** use web-app patterns (hamburger menus, cards, toasts that slide in, splash screens).
