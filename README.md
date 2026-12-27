# SupraPro

A native 1280 × 480 dashboard for the Toyota GR Supra. SupraPro runs inside **NBT Manager** on NBT Evo iDrive 6. A Mac preview lets you try layouts and typography without a car.

[**Install with NBT Manager**](docs/INSTALL.md) · [Mac preview](desktop/README.md) · [Dashboard gallery](docs/gallery/manager/README.md) · [Build and sign](docs/SUPRAPRO.md) · [Release workflow](docs/RELEASING.md)

[![SupraPro overview with simulated engine readings, speed and boost](docs/gallery/manager/live.png)](docs/gallery/manager/README.md)

## Choose a dashboard

| App | What you can try |
| --- | --- |
| **SupraPro** | Turn through eight dashboards. Press for Feeds, Manual, Signals, Session, Tyres and the optional parked brake travel test. Choose units, boost range and opening page in Manager. |
| **SupraPro Demo** | Eight animated layouts with simulated data. Pause the drive to compare screens. No diagnostic access. |

**Development status.** Check [GitHub Releases](https://github.com/levibuzolic/suprapro/releases) for signed downloads. Until the first package is published, use the Mac preview or a self-built package. Build 10 adds [five iDrive feeds](docs/telemetry-sources.md) alongside the engine readings. Build 15 requests [four factory tyre readings](docs/supralink-comparison.md) and offers a choice of speed or tyres on Overview. Vehicle support is unverified. [Parked checks](docs/SUPRAPRO.md#build-15-parked-checks) cover pedal response and intermittent air–fuel ratio readings. All gallery images use synthetic data.

[![Sprint with simulated tachometer, boost peak, speed and G trail](docs/gallery/manager/live-sprint.png)](docs/gallery/manager/live-sprint.png)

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
- [Telemetry](native/telemetry/) contains signal decoding and MOST framing. The [MOST reader](native/manager/most_reader.h) restricts requests to eleven engine readings.
- [Build checks](docs/SUPRAPRO.md) run without a car. See the [design study](docs/dashboard-design.md) and [rendering benchmark](docs/manager-benchmark.md) for visual changes.
- [Report a SupraPro issue](https://github.com/levibuzolic/suprapro/issues). Please omit vehicle identifiers, credentials and raw logs.

## Credits and licence

Thank you to **[kchan438](https://github.com/kchan438)** and the [SupraLink contributors](https://github.com/kchan438/supralink) for the original GR Supra dashboard, telemetry research, signal decoders, MOST framing and artwork. SupraPro builds on that work and retains the original renderer for [desktop comparisons](desktop/stock/). The [pre-migration source tree](https://github.com/levibuzolic/suprapro/tree/54542be8bb79c6d13d81866a352b22295515d4cd) preserves the original installer and plugin tooling.

[NBTFoundry](https://github.com/NBTFoundry) provides Manager and the SDK. The Manager renderer uses [IBM Plex Sans Condensed](https://github.com/IBM/plex) under the SIL Open Font License. See the [MIT licence](LICENSE) and [additional licence notice](licenses/idrive7-apps-LICENSE).
