# Windows Search Panel Resizer

A [Windhawk](https://windhawk.net/) mod that changes how Windows 11 Search splits its space between the results list (left) and the details panel (right). The overall window size stays the same.

## Before and after

| Before | After |
|---|---|
| ![Windows Search with the default narrow results panel](images/before.png) | ![Windows Search with a wider results panel](images/after.png) |

## Features

- One setting, **Left panel width (%)**. The right panel gets the rest.
- Default split of 55 / 45.
- Set it to 100 to hide the details panel, or 0 to hide the results list.
- Changes apply without editing the code again.
- Designed to work alongside [Start Menu Size](https://windhawk.net/mods/start-menu-size), which controls the outer window size.

## Installation

1. Install [Windhawk](https://windhawk.net/).
2. Choose **Create a new mod**.
3. Replace the sample code with the contents of [`windows-search-panel-resizer.wh.cpp`](windows-search-panel-resizer.wh.cpp).
4. Click **Compile**, then enable the mod.
5. Open Search and type an app name.

## Settings

| Left panel width (%) | Result |
|---|---|
| 55 (default) | Left 55%, right 45% |
| 63 | Left 63%, right 37% |
| 100 | Details panel hidden |
| 0 | Results list hidden |

## Compatibility

- Worked on Windows 11 25H2 (x64).
- It depends on the page layout inside Windows Search, so a Windows or Search update can stop it working without showing an error.
- It targets the web-based Search hosted by `SearchHost.exe`, not the newer native Search experience.
- Long button labels may be clipped when the right panel is narrow.

## Uninstalling

Disable or delete the mod in Windhawk. If Search still looks changed, restart it from a terminal:

```powershell
Stop-Process -Name SearchHost -Force
```

## Credits

The WebView2 interface and the `RunFromWindowThread` helper come from [m417z](https://github.com/m417z)'s Windows 11 Start Menu Styler and Start Menu Size mods.

## License

[GNU General Public License v3.0](LICENSE)
