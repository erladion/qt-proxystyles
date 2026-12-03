# LumenStyle

A modern, palette-driven `QProxyStyle` for Qt Widgets. Works with **Qt 5.12+ and Qt 6**.

- Every color comes from the palette, so `QApplication::setPalette()` or `QWidget::setPalette()`
  restyles it, for the whole app or one widget.
- Light and dark palettes are included and follow the system color scheme (Qt 6.5+).
- Hovered, pressed and toggled buttons get an accent border.
- The current tab gets an accent bar along the edge facing its page.
- Draws every standard widget type itself.

## Use it

Copy `src/LumenStyle.h` and `src/LumenStyle.cpp` into your project (both need only Qt Widgets and
moc), or add this repository as a subdirectory:

```cmake
add_subdirectory(lumenstyle)
target_link_libraries(myapp PRIVATE LumenStyle::LumenStyle)
```

```cpp
#include "LumenStyle.h"

QApplication app(argc, argv);
auto* style = new LumenStyle(LumenStyle::Theme::System);   // or Light / Dark, optional accent color
QApplication::setStyle(style);                              // the application takes ownership

// Later, at runtime:
style->setTheme(LumenStyle::Theme::Dark);
style->setAccentColor(QColor("#7c3aed"));
```

CMake uses Qt6 if it can find it, and Qt5 otherwise. Pass `-DLUMENSTYLE_QT_MAJOR_VERSION=5` (or `6`)
to choose.

## Palette

| Role | Used for |
|---|---|
| `Highlight` | The accent: hover/toggle borders, tab bar, default button, checked indicators, sliders, progress, focus |
| `HighlightedText` | Text and marks on the accent (default button, check marks) |
| `Window` / `WindowText` | Backgrounds and labels; also decides light vs dark. Borders, tracks and hover tints are mixed from these two |
| `Base` / `Text` | Fields, views, menus, tab pages; selections are a `Highlight` tint over `Base`, so text keeps its `Text` color |
| `Button` / `ButtonText` | Buttons, fixed-list combos, tool box pages, dial and slider knobs (dark) |
| `AlternateBase`, `ToolTipBase` / `ToolTipText`, `PlaceholderText` | As named |

The style installs its light or dark palette when it becomes the application style. On Qt 6 it
leaves the palette alone if the application already set one. On Qt 5, set your own palette after
`setStyle()`. `setTheme()` and `setAccentColor()` replace only roles that still match the style's own
palette. `LumenStyle::lightPalette()` and `darkPalette()` are public, as a starting point for your own.

## Coverage

Push, flat, default, menu and command-link buttons; tool buttons (auto-raise, checkable, instant
and split menus); check boxes and radio buttons; line edits, text edits, spin boxes, date/time edits
and combo boxes with menu-style popups; sliders with ticks, dials, scroll bars, determinate and busy
progress bars; tab bars in all four orientations, document mode and closable tabs; menus, menu bars,
tool bars, status bars and size grips; headers, list/tree/table selections and branch indicators;
group boxes, tool boxes, dock widgets, MDI title bars, splitters, frames, tooltips, rubber bands and
the calendar widget.

## Limitations

- State changes are instant; only the busy progress bar animates.
- Menus and tooltips have square corners.
- Dial notches aren't drawn.
