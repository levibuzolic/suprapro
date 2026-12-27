# What SupraPro can reuse from SupraLink

Keep NBT Manager for the next tests. The main differences are **which readings we request and when**. SupraLink's My Vehicle menu entry is separate from its data collectors. A native plugin would change installation and input handling without demonstrating that the car supplies more data.

Compared [SupraLink beta.9](https://github.com/kchan438/supralink/tree/v0.1.0-beta.9/native/supralink) with [SupraPro after build 14](https://github.com/levibuzolic/suprapro/tree/120a613/native/manager). Both [upstream](https://github.com/kchan438/supralink/blob/v0.1.0-beta.9/native/supralink/dashboard.h) and [local](../native/telemetry/dashboard.h) headers contain the same 35 scalar definitions and conversions. Those include 33 distinct engine identifiers, one shared by two pump readings, plus a chassis brake identifier. SupraPro's [active engine list](../native/manager/telemetry.h) has eleven entries. A decoder in the header says nothing about availability on a particular car.

## Tyres first

[SupraLink's factory worker](https://github.com/kchan438/supralink/blob/v0.1.0-beta.9/native/supralink/factory_tire_worker.c#L69-L100) sends four empty Get requests once per second on Overview. Builds 13 and 14 relied on [Manager notifications](https://github.com/NBTFoundry/manager/blob/v0.43.0/docs/most-bridge.md#host-managed-subscriptions). With notifications alone an unchanged property can expire. Blank wheels could also mean unavailable units, invalid status or missing measurements.

Build 15 replaces subscriptions with explicit reads of Vehicle `05.00` units (`C1F`), status (`C01`), pressure (`C02`) and temperature (`C09`). Manager limits transmit permission by function. The [reader](../native/manager/most_reader.h) must constrain the operation and payload. The [decoder](../native/manager/tyres.h) requires fresh prerequisites, validates corners separately and originally expired each report after 3.5 seconds. Build 21 keeps valid readings for up to 30 seconds.

Run `./tools/test-tyre-route.sh` with the pinned Manager checkout. Its in-memory test compares the policies using [Manager's own routing code](https://github.com/NBTFoundry/manager/blob/v0.43.0/src/most/most_session.cpp). Build 14's policy permits subscriptions and rejects explicit Gets. The new policy prepares all four Gets and synthetic replies produce eight values that expire. This proves neither delivery nor sensor freshness. Check all four report counts, ages and states on the Tyres page. Even a fresh reply can carry cached measurements.

If the Get path fails, check which transport SupraLink actually used. Its [Ethernet diagnostic path](https://github.com/kchan438/supralink/blob/v0.1.0-beta.9/native/supralink/collector.c#L847-L880) separately verifies the stability controller and reads wheel records with position and reception counters. That path is outside this test.

## What to try next

| Area | SupraLink beta.9 | Recommendation for SupraPro |
|---|---|---|
| Boost, RPM, oil pressure | A single grouped read can supply all three on Overview. Oil and G Meter group RPM with pressure. | Test the Overview group first, with strict response validation and fallback to individual reads. Compare actual gaps and missed readings. |
| AFR | Same engine identifier `5889` and lambda range 0.5–2.0. The displayed petrol AFR uses lambda × 14.7. | Separate out-of-range replies from late or missing replies. Faster polling cannot make an invalid sample valid. |
| Accelerator, brake, G | The visible bars use local accelerator and brake contact events. G uses local acceleration. | Keep event delivery. A numeric contact code doesn't establish proportional brake travel. Keep the separate travel test opt-in and treat clutch as a switch. |
| Oil and cooling | Adds radiator outlet temperature, fan request, turbo pump target and feedback. Pump speed and current share a reply. | Start with radiator outlet and fan request on a dedicated page. Clearly distinguish requested and measured values. Validate pump speed scaling separately. |
| Intake and fuel | Separates manifold pressure from boost, pairs actual and target rail pressure, and adds pre-throttle air and fuel temperatures. | Pair rail measurements on demand. Tank level needs a separate signed `sensors.fuel` grant. Fuel flow scaling is experimental. |
| Ignition | Groups six angles separately from timing and load. History depends on comparable readings under load. | Defer until grouped reads work reliably. Cylinder angle differences alone do not measure knock retard. |

Direct MOST supports at most 20 engine requests/s. Build 20 can raise this to 40/s for responsive Manager Ethernet reads. [SupraLink's page targets](https://github.com/kchan438/supralink/blob/v0.1.0-beta.9/native/supralink/README.md#L48-L69) include 20 ms for the Overview group and 50 ms for AFR on MOST. Actual gaps depend on response time and competing work. Preserve background monitoring, trace continuity and speed checks when prioritising visible readings.

Reuse the [group parser](https://github.com/kchan438/supralink/blob/v0.1.0-beta.9/native/supralink/collector.c#L128-L201) and [fallback logic](https://github.com/kchan438/supralink/blob/v0.1.0-beta.9/native/supralink/collector.c#L903-L946) behind Manager's existing lease. Validate exact lengths and ordered identifiers before publishing. Measure median and worst-case gaps against the individual baseline before expanding the engine allowlist.

See also [upstream pedal semantics](https://github.com/kchan438/supralink/blob/v0.1.0-beta.9/native/supralink/README.md#L11), [fuel sources](https://github.com/kchan438/supralink/blob/v0.1.0-beta.9/native/supralink/README.md#L141-L153) and [related telemetry projects](telemetry-sources.md).

## Build 16 implementation

[Cooling, Fuel and Drive](gallery/manager/README.md#live-overview-fixtures) are now implemented. Auto groups three engine measurements and falls back to individual reads. Grip, Apex and Vector now use the alternative panels below. Manual and Travel require Extended diagnostics. The [parked checks](parked-test.md) cover remaining hardware questions.

## Dashboard coverage before build 16

This audit covers the [Manager renderer](../native/manager/live.h), [Sprint](../native/manager/live_sprint.h), [shared panels](../native/sport/frame.h) and [five alternate layouts](../native/sport/lab.h). The [gallery](gallery/manager/README.md) uses synthetic data. A screenshot with numbers does not verify a vehicle feed.

| Screen | Data used by the live app | Recommendation |
|---|---|---|
| Overview | RPM, boost and 30-second peak, oil temperature and pressure, coolant, gearbox, intake, AFR, accelerator, outside temperature, speed or tyres | Keep speed as default. Offer tyres once verified. Keep an unavailable AFR distinct from zero. |
| Sprint | RPM, speed, boost and peak, G trail and five-second peak | Keep. Check both acceleration axes on Feeds if the plot is empty. |
| Grip | RPM, G trail, peak, magnitude and axes, accelerator, brake contact, four wheel pairs | Replace the wheel panel with speed while tyre support is experimental. |
| Apex | Boost and peak, RPM, speed, oil and coolant temperatures, accelerator, brake contact, four wheel pairs | Use oil pressure, intake and gearbox temperatures in the wheel panel. |
| Orbit | RPM, speed, boost and peak, oil and coolant temperatures, G trail and peak, accelerator, brake contact | Keep. The G plot relies on paired events. |
| Shift | RPM and shift lights, speed, boost, accelerator, brake contact, oil and coolant temperatures | Keep. The lights use RPM alone. No gear estimate required. |
| Trace | Speed, RPM, boost peak and eight seconds of boost, accelerator and brake contact | Keep the switch trace and gaps for unavailable samples. |
| Vector | Speed, G trail, axes and peak, four wheel pairs | Try a directional G history in the wheel panel, or leave Vector in the layout gallery until distinct from Grip. |

The following design principles informed the changes. Prefer a fixed selection for each session so intermittent signals cannot move the instruments around. Keep a diagnostic path for unsupported feeds and retain individual wheel gaps when only some corners are available.

### What the data supports

- **Engine** — Ten of eleven readings have appeared together. AFR has worked intermittently. An out-of-range lambda reply is different from a missing reply. Keep it on Signals and track both in Session. A fresh count measures response validity, not calibration accuracy.
- **Motion** — [Manager events](../native/manager/feeds.h) can supply accelerator, speed and RPM with engine fallback. Paired acceleration events have been seen. Axis signs, scaling and freshness during motion still need validation. G magnitude, trail and peak are calculated locally. The brake and accelerator labels around a G circle indicate directions.
- **Wheels** — Four pressures and four temperatures remain unverified. Zero counts for units, status, pressure and temperature after engine recovery put the first check upstream of unit conversion. Keep Tyres accessible for the [next test](parked-test.md).
- **Controls** — The live dashboard treats brake contact as a switch. A proportional brake bar in the simulation is not evidence of pedal travel. The optional DSC travel request returned a rejection. The clutch has shown two states and the gear code has stayed at zero while parked. Neither is used on a main screen. Keep raw Manual and Travel checks out of the everyday rotation once diagnostics have a separate entry point.

### Which additional identifiers matter

The [beta.9 page masks and scalar table](https://github.com/kchan438/supralink/blob/v0.1.0-beta.9/native/supralink/dashboard.h) account for 22 engine identifiers beyond the eleven in SupraPro. These counts exclude separate load qualification, event feeds and chassis requests.

| Group | Additional identifiers | What they supply |
|---|---:|---|
| Cooling | 4 | Radiator outlet, fan request, turbo pump target and combined pump speed/current feedback |
| Intake and fuel | 6 | Manifold pressure, pre-throttle temperature, rail actual and target, fuel temperature and experimental flow |
| Ignition | 9 | Six cylinder angles and three timing values |
| Other pump probes | 3 | Target, actual and current definitions outside the standard cooling page mask |

Start with session peaks for the temperatures already available. Then consider a dedicated cooling page and matched rail pressures on demand. Test grouped reads against individual reads before adding steady traffic. Keep optional probes outside the default polling loop.

## Vehicle discovery

SupraLink beta.9 [registers a controller](https://github.com/kchan438/supralink/blob/v0.1.0-beta.9/native/supralink/factory_tire_worker.c#L57-L96) and uses [target connection events](https://github.com/kchan438/supralink/blob/v0.1.0-beta.9/native/src/most/dsi_client.c#L312-L335). Its [wheel merge](https://github.com/kchan438/supralink/blob/v0.1.0-beta.9/native/supralink/factory_tires.h#L55-L99) keeps available Ethernet diagnostic fields and fills gaps from the factory service. The [Manager 0.43 tunnel](https://github.com/NBTFoundry/manager/blob/v0.43.0/src/most/service_tunnel.cpp#L137-L147) exposes a registry without those connection events. Automatic destination selection still requires a matching ring node on that host.

In a synthetic registry containing only an off-ring Vehicle 05.00, build 17 skipped all requests. Build 18 keeps the ring path first and uses the [Manager 0.57.1 gateway exception](https://github.com/NBTFoundry/manager/blob/v0.57.1/src/most/gateway_get.cpp) for empty C02 and C09 Gets only. No destination is hardcoded. Replies must come from the selected source. The gateway exception excludes C1F and C01, so valid units and status must arrive independently. Build 20 also accepts iDrive configuration through vehicle.units when C1F is absent. No new diagnostics or wake requests are issued.

Run both in-memory tests after preparing the Manager build dependencies. The second checkout supplies host test code only.

```sh
./tools/test-tyre-route.sh
git clone --depth 1 --branch v0.57.1 https://github.com/NBTFoundry/manager.git build/manager/latest
MANAGER_SOURCE=build/manager/latest ./tools/test-tyre-route.sh
```

The 0.43 host refuses both gateway Gets and the app stops polling that route. The 0.57.1 host accepts both. Synthetic wheel values remain hidden until valid status and units arrive and subsequent measurements pass validation. This test does not establish the vehicle's registry contents or whether the factory service sends unsolicited metadata.
