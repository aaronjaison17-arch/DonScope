# DonScope

A lightweight, native Windows custom crosshair overlay.

DonScope draws a customizable crosshair on top of other applications using a
transparent, click-through, always-on-top overlay window. It is written in
**C++20** with the **Win32 API**, **Direct2D-free software rendering** (a small
hand-written antialiased rasterizer blitted with `UpdateLayeredWindow`), and the
**Windows Imaging Component (WIC)** for PNG loading. Configuration is stored as
JSON under the user's AppData directory.

The primary design goal is **extremely low resource consumption**: the overlay
only redraws when something actually changes, there are no continuous render
loops, no background worker threads, and no polling.

---

## Features

- **Overlay**
  - Transparent, borderless, always-on-top, click-through overlay.
  - Does not steal keyboard or mouse focus; no taskbar entry.
  - Multi-monitor aware; the crosshair is drawn on the selected monitor.
  - Default position is the exact center of the primary monitor.
  - Redraws only on change (settings, monitor connect/disconnect, resolution
    change, display DPI change).

- **Crosshair shapes**
  - Standard cross, dot, circle, square, cross-with-center-dot,
    circle-with-center-dot, and custom PNG image.

- **Appearance**
  - Adjustable size, thickness, center gap, color (native color picker),
    opacity, optional outline with its own color and thickness.

- **Positioning**
  - Center-on-monitor or precise absolute X/Y coordinates.
  - Monitor selection (primary + each attached monitor).
  - Reset-to-center.

- **PNG support**
  - Native file picker, transparency preserved (no opaque flattening),
    aspect ratio preserved, adjustable displayed size and opacity, live preview.
  - Corrupt/unsupported files are rejected gracefully.

- **Main interface** (dark theme, purple accent)
  - Dashboard, Crosshair Editor, Position, and Settings pages.
  - Live preview that updates as you edit.
  - Custom-drawn controls (buttons, toggles, sliders, color swatches, dropdowns).

- **System tray**
  - Right-click menu: Open Main Window, Enable/Disable Overlay,
    Hide/Show Crosshair, Settings, Exit.
  - Closing the main window minimizes to the tray; only **Exit** terminates.

- **Configuration**
  - Auto-save on change; restored on startup.
  - Stored at `%APPDATA%\DonScope\config.json`.
  - Multiple named presets (create / rename / select / delete) and
    Restore Defaults.
  - Imported images are referenced by path, not embedded in JSON.

- **Global hotkeys** (configurable, conflict-tolerant)
  - Toggle overlay, toggle crosshair, reset position, next preset.

- **Reliability**
  - Single instance (a second launch focuses the running instance).
  - Handles monitor connect/disconnect and resolution changes.
  - Launch-on-Windows-startup and start-minimized options.

> Note: third-party overlays do not work with every fullscreen configuration
> (e.g. exclusive fullscreen). DonScope works with normal desktop use and
> borderless/windowed applications and simply stays hidden where an overlay is
> not supported. It never touches game memory or injects into other processes.

---

## Building

### Prerequisites

- Windows 10 / 11 (x64).
- **Visual Studio Build Tools** with the *Desktop development with C++* workload
  (MSVC v14x, C++20) and a **Windows 10/11 SDK** (10.0.26100 or newer).

The script expects the Build Tools at:

```
C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools
```

If your installation is elsewhere, edit `VSROOT` / the `vcvars64.bat` path at
the top of `build.bat`.

### Build (Release)

```bat
build.bat
```

This compiles all sources with `/O2 /MT` (static runtime, standalone exe) and
links a Release `bin\DonScope.exe` with minimal dependencies. The output is a
single standalone executable.

---

## Packaging & distribution

Run:

```bat
package.bat
```

This builds a Release and produces, under `dist\`:

- `DonScope-<version>-portable.zip` — a ready-to-run folder (no install).
- `DonScope-<version>-setup.exe` — a Windows installer (requires the free
  [Inno Setup 6](https://jrsoftware.org/isdl.php); if it is not installed the
  script still produces the portable ZIP and prints a reminder).

The package contains `DonScope.exe`, `settings_bg.png` (the dashboard artwork,
loaded at runtime), `LICENSE.txt`, and this README.

### Code signing (optional)

Windows SmartScreen shows an "unknown publisher" warning for unsigned apps. To
sign the binaries, install an Authenticode certificate and set environment
variables before running `package.bat`:

```bat
set DON_SIGN_PFX=path\to\certificate.pfx
set DON_SIGN_PASS=your-password
set DON_SIGN_TIMESTAMP=http://timestamp.digicert.com
package.bat
```

When these are not set, the binaries are left unsigned.

---

## Licensing (selling DonScope)

DonScope uses **offline license keys** signed with ECDSA P-256. Only the public
key is embedded in the app; the private key lives in the seller's keygen tool
and is never shipped. No server or internet connection is required to activate.

### One-time setup (seller)

1. Build the keygen tool:

   ```bat
   tools\keygen\build-keygen.bat
   ```

2. Generate a keypair (keep `private_key.hex` secret — it is gitignored):

   ```bat
   tools\keygen\keygen.exe gen tools\keygen\
   ```

   This writes `tools\keygen\private_key.hex` and `public_key.hex` and prints a
   C initializer. Paste that initializer into `src\license_pubkey.h`, then
   rebuild with `build.bat`. (The repository already ships a generated keypair;
   regenerate only if you want your own.)

### Selling a license

For each buyer, mint a key (validity in days; `0` = never expires):

```bat
tools\keygen\keygen.exe mint tools\keygen\private_key.hex "Jane Buyer" 365
```

Email the printed key to the buyer. On first launch DonScope shows an
activation window; the buyer pastes the key, which is verified offline and
stored at `%APPDATA%\DonScope\license.key`.

> Keep `tools\keygen\private_key.hex` private. Anyone with it can mint keys.
> `package.bat` never includes the keygen tool or the private key in `dist\`.

---

## Usage

- Run `bin\DonScope.exe`.
- The main window opens (unless *Start minimized to tray* is enabled).
- The crosshair appears at the center of the primary monitor.
- Right-click the tray icon for quick actions.
- All settings are under the main window; changes apply and save immediately.

### Default hotkeys

None are bound by default. Open **Settings → Global Hotkeys**, click a key
button, then press the desired combination (Esc cancels).

---

## Project layout

```
src/
  main.cpp        Entry point (wWinMain)
  app.*           Application controller, message loop, tray/hotkey wiring
  config.*        Configuration model + JSON load/save, presets, AppData path
  json.*          Minimal dependency-free JSON parser/writer
  raster.*        Premultiplied antialiased software rasterizer (shapes/image)
  image.*         WIC PNG loader (alpha preserved)
  overlay.*       Layered click-through overlay window + crosshair renderer
  tray.*          System tray icon + context menu
  hotkeys.*       Global hotkey registration
  widgets.*       Custom dark-themed widget toolkit
  settings.*      Main settings window (Dashboard/Crosshair/Position/Settings)
  license.*       Offline license-key verification + activation window
  license_pubkey.h Embedded ECDSA P-256 public key (safe to ship)
  util.h          UTF-8/UTF-16 and color helpers
  DonScope.rc     Resources (manifest, version info)
  app.manifest    DPI-awareness (PerMonitorV2) + common-controls v6
build.bat         MSVC Release build script
package.bat       Build + stage + portable ZIP + installer (+ optional signing)
installer/
  DonScope.iss    Inno Setup installer script
tools/keygen/     Seller keygen/mint tool (NEVER distribute private_key.hex)
LICENSE.txt       End User License Agreement
```

## Performance notes

- The overlay is a per-pixel-alpha layered window backed by a DIB section that
  is only re-rendered when the crosshair or its geometry changes.
- No timers, no animation loop, no worker threads; the process idles in the
  standard Win32 message loop.
- Graphics resources (DIB, DC, brushes, fonts, icons) are released on shutdown
  and when no longer needed.