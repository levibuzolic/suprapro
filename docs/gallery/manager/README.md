# SupraPro · Manager renderer

![SupraPro launcher icon](icon.png)

The [same artwork](../../../native/manager/badge.py) supplies the macOS Dock icon and the 256 × 256 RGBA PNG in both Manager packages. Use the app name to distinguish **SupraPro Demo** (simulation) from **SupraPro** (engine readings). Manager displays 48 or 96 pixel tiles and a 128 pixel review preview. Earlier builds through build 6 use dial icons.

These 1280 × 480 frames use the [standalone module’s canvas](../../../native/manager/canvas.h) compiled for the host. They are **simulations**. Timing, panel colour, OpenGL presentation and controller behaviour still need a parked test. Compare the [Mac preview](../README.md) at the same timestamp.

| Sport | Lab |
| --- | --- |
| [Overview](overview.png) | [Apex](apex.png) |
| [Sprint](sprint.png) | [Orbit](orbit.png) |
| [Grip](grip.png) | [Shift](shift.png) |
| | [Trace](trace.png) |
| | [Vector](vector.png) |

![Simulated Apex layout in the Manager renderer](apex.png)

Run `./tools/build-manager.sh --gallery` after a shared design change and review the results. Verify with `./tools/build-manager.sh --check-gallery`. See the [Manager build guide](../../SUPRAPRO.md).

## Live overview fixtures

Build 9 can show iDrive’s accelerator position on Overview and Sprint. Signals and Session always describe the eleven MOST queries. These fixtures use the native telemetry renderer and **synthetic** DME replies from host tests. The host test adds the amber simulation label. The live executable contains no fixture data.

- [All eleven channels available](live.png) shows the sampled boost peak, RPM, engine data, speed and pedal.
- [Sprint](live-sprint.png) uses the same readings with a full-width tachometer and central speed.
- [Session](live-session.png) shows a 30-second synthetic run where AFR recovers in the final six seconds.
- [Mixed units](live-units.png) shows °F, mph, boost in bar on a 25 PSI scale and oil pressure in kPa.
- [Partial readings](live-partial.png) shows expired or rejected signals as dashes while fresh temperatures and oil pressure remain visible.
- [Signal ages](live-signals.png) shows the same partial sample with seven fresh readings, three expired readings and an out-of-range RPM response.
- [AFR unavailable](live-afr.png) shows an out-of-range lambda sample while the other ten signals remain fresh.
- [Gateway busy](live-busy.png) shows the cleared display when another tester holds the gateway.

Refresh with `./tools/build-manager.sh --live --gallery` and compare with `./tools/build-manager.sh --live --check-gallery`.
