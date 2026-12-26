# SupraPro on macOS

From the checkout root, run `./tools/preview.sh` with Xcode Command Line Tools and Python 3 with venv and pip. The first build installs Pillow into an isolated environment under `build/preview`. Subsequent runs rebuild the atlas and app locally. Close the previous window before rebuilding. To reopen without compiling, double-click `build/preview/SupraPro Preview.app`.

[Browse the dashboard gallery](../docs/gallery/README.md) for all thirteen pages and the fullscreen comparisons. Run `./tools/preview.sh --gallery` to refresh the linked screenshots. Inspect them and commit updated PNGs with the design. Use `./tools/preview.sh --check-gallery` to verify the saved pixels against a fresh render.

The AppKit toolbar sits outside the 1280 × 480 image. On Retina displays the image occupies 1280 × 480 points with interpolation disabled. Use the exported PNGs for pixel measurements.

| Control | Action |
| --- | --- |
| Space | Pause or resume the simulated clock |
| L | Switch between Lab and Sport, remembering each page |
| T in Lab | Start or stop switching layouts every eight seconds |
| M | Cycle Sport, Native, Centred and Stock, or leave Lab for Sport |
| B in Sport or Lab | Cycle Flat, Soft and Round ends on the boost sweep |
| S | Cycle Drive, Hot, Stale and Missing fixtures |
| 1–3 in Sport | Select Overview, Sprint or Grip |
| 1–5 in Lab | Select Apex, Orbit, Shift, Trace or Vector |
| 1–5 in original modes | Select Home, Oil & Cooling, Intake & Fuel, Ignition or G Meter |
| Arrow keys or footer tabs | Move through all eight Sport and Lab pages in dial order, or through the five pages in an original mode |
| Q | Quit |

## Touring the five racing layouts

Run `./tools/preview.sh --tour` for a continuous 40-second loop or `./tools/preview.sh --lab` to open Apex and control the pace yourself. **Space** freezes both the tour and the drive. Press **1–5** or use the arrow keys to compare layouts at the same instant. Manual page selection stops the tour. Press **T** to resume cycling, or use the Lab settings menu. **L** returns to the last Sport page.

Each [Lab layout](../docs/gallery/README.md#lab) uses the same simulated drive, unit preferences, boost scale and data states as Sport. Apex puts speed above fluid temperatures and maps tyre temperatures onto the axles. Orbit wraps a tachometer around speed. Shift pairs a strip of RPM lights with upright pedal gauges. Trace shows eight seconds of boost and pedal history. Vector centres cornering forces between tyres and directional readings. The red zones and light thresholds are design experiments. No live signal or shift recommendation is involved.

## Sport

Sport opens by default. Overview combines boost, engine readings, tyres and pedals. Sprint pairs boost and speed with a G-meter. Grip pairs that meter with combined and directional G, tyres and pedals. The 7,000 RPM strip and −15 to 30 PSI scale are design choices for the simulation. The amber triangle outside the boost arc points to the highest reading in the last 30 seconds. The value beneath the dial uses the selected boost unit. Sport replays 20 Hz simulated readings including a lead-in before launch. Pausing freezes the window. Stale and Missing hide the peak. Soft and Round sweeps end cleanly, while Flat retains a white line at the live reading.

Open **Sport settings** to select °C or °F, km/h or mph, and PSI, bar or kPa independently for boost, oil and tyres. The defaults are °C, km/h and PSI with Soft sweep ends. macOS remembers selections locally. The original layouts and deterministic captures ignore these preferences. Pause on Overview and press B to compare sweep ends without changing the pointer position.

Open **Sport settings → Boost scale…** to set the maximum (15–60 PSI) and high mark (Off or 1 PSI up to one below the maximum). Restore Defaults sets a 30 PSI maximum and turns the high mark off. Both are display choices for simulated data. No factory limit is implied. The scale keeps a fixed −15 PSI floor. The controls show equivalent values for bar and kPa in whole-PSI steps. Changing units preserves the physical range. When enabled, a thin red line runs outside the track from the high mark to the maximum. Above the maximum the pointers stop at the end while the numbers still show the measured values.

In Sport, Drive cycles simulated tyre temperatures over one minute, with a 3 °C difference between wheels. Overview and Grip map the unrounded sensor value to the same colour in either display unit. The default scale moves from blue through teal at 35 °C, stays green through roughly 50 °C, then turns amber and reaches red at a displayed 60 °C. Stale values turn grey and absent readings show a dash. The [provisional display settings](../docs/PILOT_SPORT_4S_TPMS_TEMPERATURES.md) do not establish grip or safety limits.

Sprint and Grip plot the last five seconds of paired acceleration samples and show the largest combined G in that window. The fixture replays a synthetic 20 Hz stream. The trail clears on invalid samples or gaps over 250 ms. Pausing freezes sample time and fading.

## Sharing Sport with the head unit

Edit [frame.h](../native/sport/frame.h) for the shared components and Sport pages, [lab.h](../native/sport/lab.h) for the five experiments, [settings.h](../native/sport/settings.h) for display conversions and [trail.h](../native/sport/trail.h) for G history. The portable C++98 code uses the dashboard's source units (°C, PSI and mph) and applies warning limits before display conversion. Run `./tools/test-sport.sh` to exercise it on the host and compile an ARMv7 object with a test canvas. This checks compilation only.

The [Mac canvas](sport.mm) implements drawing primitives with Core Graphics and Core Text. It uses semi-condensed system numerals with tabular spacing, a foot on the 1 and straight-sided 6 and 9. Labels use Avenir Next Demi Bold. Changing values align by their advance width so neighbouring digits stay put. No fonts are bundled. For identical pixels, a portable software canvas with licensed glyph and icon atlases could run on both platforms. AppKit and QNX Screen would only present its buffers.

The separate [SupraPro Manager module](../docs/SUPRAPRO.md) runs these layouts with an independent software canvas, IBM Plex Sans Condensed and the same [simulated drive](../native/sport/simulation.h). Its [host renders](../docs/gallery/manager/README.md) show the typography differences. Live readings, touch input and settings persistence remain future work. The original SupraLink plugin still uses its own renderer.

## Original layouts

Pause on Home and press M twice to compare the boost digits and small labels against stock. Stock uses the integer sampling in [fullscreen.h](../native/supralink/fullscreen.h), repeating 108 columns and 34 rows. Centred preserves the 1172 × 446 artwork with 54 px side margins and 17 px above and below. Native moves intact panels apart on a 1280 × 480 canvas and anchors the footer at the bottom. All three use the same source glyphs and sprites.

## Experiment and verify

- Edit `present()` in [render.cpp](render.cpp) to adjust spacing. Keep cuts in blank gutters. Update `footerTab()` if you move the footer.
- Edit [simulation.h](../native/sport/simulation.h) for shared synthetic values, `classicDrive()` for original page fixtures and `overview()` for gauge and readout choices. The original layouts use °C and PSI, with km/h in the toolbar. The original fuel display follows the PSI setting.
- The three original layouts read the bundled XML and image ZIP through `fullscreen_art.py`. They use the production readout, boost arc, topic and warning colour code. Labels baked into backgrounds need new artwork to change typefaces. The host handles composition and simulated states separately from the QNX plugin. It does not run the collector, emulate iDrive, or test actual sensor timing.
- Run `./tools/preview.sh --capture` for 118 deterministic frames and regression checks. Files under `build/preview` use `<layout>-<page 1–5>-<scene 0–3>.png` in toolbar order, e.g. `native-1-0.png`. The checks cover footer targets, page changes, pixel preservation and every stock sampling coordinate.

## Upstream SupraLink vehicle build

The [vehicle build](../tools/build-native.sh) is independent. The preview does not write to the installer or vehicle payload. An ARM object alone cannot run on the head unit.

The Clang route needs ARM-capable Clang, `ld.lld`, `readelf`, `sha256sum`, Python with Pillow and a host C++ compiler with zlib. It also needs these local inputs outside version control.

- Under `STAGED_ROOT` for T24081I, `opt/hmi/ID5/lib/{libAppFramework.A.so,libCoreFramework.A.so}` and `lib/{libstdc++.so.6,libsocket.so.3,libz.so.2}`.
- Under `SUPRALINK_LOCAL_INPUTS` (default `local-inputs`), `libc-imports.S` and `crt/{crt1.o,crti.o,crtbegin.o,crtend.o,crtn.o}`.

The alternate SDK build uses QNX SDP 6.5 and qcc. Neither path establishes compatibility with T23235J.
