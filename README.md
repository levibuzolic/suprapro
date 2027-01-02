# SupraPro

A native 1280 × 480 dashboard for the Toyota GR Supra. SupraPro runs inside **NBT Manager** on NBT Evo iDrive 6. A Mac preview lets you try layouts and typography without a car.

[**Install with NBT Manager**](docs/INSTALL.md) · [Mac preview](desktop/README.md) · [Dashboard gallery](docs/gallery/manager/README.md) · [Build and sign](docs/SUPRAPRO.md) · [Release workflow](docs/RELEASING.md)

[![Daily with simulated temperatures and tyre readings](docs/gallery/manager/live-daily.png)](docs/gallery/manager/README.md)

## Choose a dashboard

| App | What you can try |
| --- | --- |
| **SupraPro** | Turn between **Daily**, **Sport** and **Track**. Tilt up or down for Dials or Tiles. Press for Actions to open Diagnostics or Review, or to start recording. Extended diagnostics adds parked tests. |
| **SupraPro Demo** | Eight animated layouts with simulated data. Pause the drive to compare screens. No diagnostic access. |

**Development status.** Check [GitHub Releases](https://github.com/levibuzolic/suprapro/releases) for signed downloads. If a package is unavailable, use the Mac preview or a self-built package. Build 26 keeps Manager engine reads as the default. [Sources](docs/telemetry-sources.md) compares engine and iDrive data. [Health reports](docs/HEALTH.md) contain counts and timing. [Optional recordings](docs/INSTALL.md#record-and-export) also contain values, including speed and driver inputs. All gallery images are simulations. The [parked checks](docs/parked-test.md) still need vehicle validation.

[![Sport with simulated boost, shift lights, driver inputs and G-force](docs/gallery/manager/live-sport.png)](docs/gallery/manager/live-sport.png)

Build 26 adds an optional [one-minute parked check](docs/parked-test.md). [Retrieve the report](docs/PULL-CHECK.md) to review feed timing and coverage without copying screen values.

## Run on a Mac

Install Xcode Command Line Tools and Python 3, then run

```sh
git clone https://github.com/levibuzolic/suprapro.git
cd suprapro
./tools/preview.sh --tour
```

Press **Space** to freeze the drive, **1–5** to compare layouts and **L** to switch to Sport. For the head-unit renderer, try [offline replay](docs/REPLAY.md).

## Develop

- [Shared C++ layouts](native/sport/) draw through the [Manager software canvas](native/manager/) and [Mac preview](desktop/).
- [Telemetry](native/telemetry/) contains signal decoding and MOST framing. The [MOST reader](native/manager/most_reader.h) limits engine reads to [eleven core identifiers](native/manager/telemetry.h) and [nine optional identifiers](native/manager/auxiliary.h).
- [Build checks](docs/SUPRAPRO.md) run without a car. See the [design study](docs/dashboard-design.md) and [rendering benchmark](docs/manager-benchmark.md) for visual changes.
- [Report a SupraPro issue](https://github.com/levibuzolic/suprapro/issues). Please omit vehicle identifiers, credentials and raw logs.

## Credits and licence

Thank you to **[kchan438](https://github.com/kchan438)** and the [SupraLink contributors](https://github.com/kchan438/supralink) for the original GR Supra dashboard, telemetry research, signal decoders, MOST framing and artwork. SupraPro builds on that work and retains the original renderer for [desktop comparisons](desktop/stock/). The [pre-migration source tree](https://github.com/levibuzolic/suprapro/tree/54542be8bb79c6d13d81866a352b22295515d4cd) preserves the original installer and plugin tooling.

[NBTFoundry](https://github.com/NBTFoundry) provides Manager and the SDK. The Manager renderer uses [IBM Plex Sans Condensed](https://github.com/IBM/plex) under the SIL Open Font License. See the [MIT licence](LICENSE) and [additional licence notice](licenses/idrive7-apps-LICENSE).
