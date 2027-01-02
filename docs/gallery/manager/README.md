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

Build 26 opens on Daily by default. Turn to Sport and Track. [Actions](live-actions.png) opens Diagnostics, Review and the optional Parked tests group. See the [control guide](../../INSTALL.md#build-26-controls). These fixtures use the native telemetry renderer and **synthetic** DME replies from host tests. The host test adds the amber simulation label. The live executable contains no fixture data.

Tilt up or down or select **Change layout** in Actions. Each page remembers its choice for this launch. Pit follows Track. The newest half-second of the 30-second history appears at the right of each chart.

| Page | Dials | Tiles |
| --- | --- | --- |
| Daily | [Oil temperature, fluid readings and tyres](live-daily.png) | [Four temperatures around a wheel diagram](live-daily-tiles.png) |
| Sport | [Boost history, shift lights and G-force](live-sport.png) | [Same shift lights, boost dial and larger oil pressure, intake and AFR](live-sport-tiles.png) |
| Track | [Oil pressure dial and stint peaks](live-track.png) | [Three large engine readings](live-track-tiles.png) |
| Pit review | [Pressure dial and wheel readings](live-pit.png) | [Temperature peaks and wheel readings](live-pit-tiles.png) |

![Simulated Daily page](live-daily.png)
![Simulated Track page](live-track.png)

### Review and detail pages

- [Waiting for engine](live-waiting.png) and [Reconnecting](live-reconnecting.png) distinguish first contact from a lapse in previously available data.
- [All eleven channels available](live.png) shows the sampled boost peak, RPM, engine data, speed and pedal.
- [Sprint](live-sprint.png) uses the same readings with a tachometer, central speed and five-second G trail.
- [Grip](live-grip.png) shows the two axes, speed and brake contact.
- [Apex](live-apex.png), [Orbit](live-orbit.png) and [Shift](live-shift.png) offer alternative speed and RPM displays.
- [Trace](live-trace.png) fits the boost and accelerator scales to eight seconds of samples. Brake contact stays ON or OFF.
- [Vector](live-vector.png) overlays the live red trail on the blue area reached since launch. The left panel gives five numeric peaks. Compare the [expanded range](live-vector-high.png) and [held marker during a gap](live-vector-held.png).
- [Negative boost](live-vacuum.png) shows a synthetic −7.4 PSI reply with the arc at its −5 PSI limit.
- [Cooling](live-cooling.png) shows the radiator, fan request and turbo pump. [Missing readings](live-cooling-error.png) distinguish a timeout from a rejected identifier.
- [Fuel](live-fuel.png) compares manifold pressure with boost and fuel rail pressure with its target.
- [Drive](live-drive.png) tracks peaks until exit or a foreground interruption. A Session reset leaves them intact.

![Cooling dashboard](live-cooling.png)
![Fuel dashboard](live-fuel.png)
![Drive summary](live-drive.png)
![Directional G history](live-vector.png)

### Diagnostics and display states

- [Sources](live-feeds.png) compares the selected value and age with DME readings and the last valid iDrive events. It shows raw brake contact alongside the switch state. Invalid and Reset distinguish unusable events and sequence rollbacks from held readings. The simulation label replaces the dial hint in these captures.
- [Parked check](live-check.png) shows the automatic page sequence and optional input tests. [Finished](live-check-done.png) shows the run number and save result. See the [one-minute procedure](../../parked-test.md).
- [Health](live-health.png) separates untested, unavailable and unsupported engine readings and shows timing, misses and [report status](../../HEALTH.md) since launch. The lower panel shows four engine sample rates for the named dashboard. The footer Hz count measures diagnostic replies. Session reset leaves these counts intact.
- [Session](live-session.png) shows a 30-second synthetic run. The out-of-range counter remains visible after AFR recovers and clears on Session reset.
- The default boost scale uses [−0.3 to 1.0 bar](live-bar.png) or [−30 to 100 kPa](live-kpa.png). Both frames show the same pressure as the PSI overview.
- [Mixed units](live-units.png) shows °F, mph, boost in bar on a 25 PSI scale and oil pressure in kPa.
- [Partial readings](live-partial.png) shows expired or rejected signals as dashes while fresh temperatures and oil pressure remain visible.
- [Manual](live-manual.png) shows a binary clutch switch and a stream of gear events with no usable gear. Code zero is unavailable, not neutral.
- [Tyres](live-tyres.png) shows wheel readings, report ages, request totals, Manager handoffs, failures and unexpected sources. [iDrive units](live-tyres-cds.png) shows a synthetic gateway session with a valid CDS configuration and fresh wheel status. [Held readings](live-tyres-held.png) shows older reports during the 30-second display window. [Gateway unavailable](live-tyres-gateway.png) shows a registered gateway after Manager declines both requests. [Overview with tyres](live-overview-tyres.png) replaces the speed panel through Manager settings.
- [Travel](live-travel.png) shows synthetic pedal travel and contact data for the opt-in parked test.
- [Travel error](live-travel-error.png) illustrates a synthetic negative response. Build 12 distinguishes identity and measurement failures.
- [Signal ages](live-signals.png) shows the same partial sample with seven fresh readings, three expired readings and an out-of-range RPM response.
- [AFR unavailable](live-afr.png) shows an out-of-range lambda sample while the other ten signals remain fresh.
- [Gateway busy](live-busy.png) retains fresh temperatures and speed while the gateway is busy.

Refresh with `./tools/build-manager.sh --live --gallery` and compare with `./tools/build-manager.sh --live --check-gallery`.
