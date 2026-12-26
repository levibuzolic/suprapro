# SupraLink on macOS

From the checkout root, run `./tools/preview.sh` with Xcode Command Line Tools and Python 3 with venv and pip. The first build installs Pillow into an isolated environment under `build/preview`. Subsequent runs rebuild the atlas and app locally. Close the previous window before rebuilding. To reopen without compiling, double-click `build/preview/SupraLink Preview.app`.

The AppKit toolbar sits outside the 1280 × 480 image. On Retina displays the image occupies 1280 × 480 points with interpolation disabled. Use the exported PNGs for pixel measurements.

| Control | Action |
| --- | --- |
| Space | Pause or resume the simulated clock |
| M | Cycle Native, Centred and Stock while keeping the same page |
| S | Cycle Drive, Hot, Stale and Missing fixtures |
| 1–5, arrow keys or footer icons | Select Home, Oil & Cooling, Intake & Fuel, Ignition or G Meter |
| Q | Quit |

Pause on Home and press M twice to compare the boost digits and small labels against stock. Stock uses the integer sampling in [fullscreen.h](../native/supralink/fullscreen.h), repeating 108 columns and 34 rows. Centred preserves the 1172 × 446 artwork with 54 px side margins and 17 px above and below. Native moves intact panels apart on a 1280 × 480 canvas and anchors the footer at the bottom. All three use the same source glyphs and sprites.

## Experiment and verify

- Edit `present()` in [render.cpp](render.cpp) to adjust spacing. Keep cuts in blank gutters. Update `footerTab()` if you move the footer.
- Edit `drive()` for synthetic values and `overview()` for gauge and readout choices. The host supplies °C and PSI independently. Speed in km/h appears in the toolbar. The original fuel display follows the PSI setting.
- The preview reads the bundled XML and image ZIP through `fullscreen_art.py`. It uses the production readout, boost arc, topic and warning colour code. Labels baked into backgrounds need new artwork to change typefaces. The host handles composition and simulated states separately from the QNX plugin. It does not run the collector, emulate iDrive, or test actual sensor timing.
- Run `./tools/preview.sh --capture` for 60 deterministic frames and regression checks. Files under `build/preview` use `<layout>-<page 1–5>-<scene 0–3>.png` in toolbar order, e.g. `native-1-0.png`. The checks cover footer targets, page changes, pixel preservation and every stock sampling coordinate.

## Vehicle build boundary

The [vehicle build](../tools/build-native.sh) is independent. The preview does not write to the installer or vehicle payload. An ARM object alone cannot run on the head unit.

The Clang route needs ARM-capable Clang, `ld.lld`, `readelf`, `sha256sum`, Python with Pillow and a host C++ compiler with zlib. It also needs these local inputs outside version control.

- Under `STAGED_ROOT` for T24081I, `opt/hmi/ID5/lib/{libAppFramework.A.so,libCoreFramework.A.so}` and `lib/{libstdc++.so.6,libsocket.so.3,libz.so.2}`.
- Under `SUPRALINK_LOCAL_INPUTS` (default `local-inputs`), `libc-imports.S` and `crt/{crt1.o,crti.o,crtbegin.o,crtend.o,crtn.o}`.

The alternate SDK build uses QNX SDP 6.5 and qcc. Neither path establishes compatibility with T23235J.
