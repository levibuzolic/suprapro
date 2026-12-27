# What SupraPro can reuse from SupraLink

Keep NBT Manager for the next tests. The main differences are **which readings we request and when**. SupraLink's My Vehicle menu entry is separate from its data collectors. A native plugin would change installation and input handling without demonstrating that the car supplies more data.

Compared [SupraLink beta.9](https://github.com/kchan438/supralink/tree/v0.1.0-beta.9/native/supralink) with [SupraPro after build 14](https://github.com/levibuzolic/suprapro/tree/120a613/native/manager). Both [upstream](https://github.com/kchan438/supralink/blob/v0.1.0-beta.9/native/supralink/dashboard.h) and [local](../native/telemetry/dashboard.h) headers contain the same 35 scalar definitions and conversions. Those include 33 distinct engine identifiers, one shared by two pump readings, plus a chassis brake identifier. SupraPro's [active engine list](../native/manager/telemetry.h) has eleven entries. A decoder in the header says nothing about availability on a particular car.

## Tyres first

[SupraLink's factory worker](https://github.com/kchan438/supralink/blob/v0.1.0-beta.9/native/supralink/factory_tire_worker.c#L69-L100) sends four empty Get requests once per second on Overview. Builds 13 and 14 relied on [Manager notifications](https://github.com/NBTFoundry/manager/blob/v0.43.0/docs/most-bridge.md#host-managed-subscriptions). With notifications alone an unchanged property can expire. Blank wheels could also mean unavailable units, invalid status or missing measurements.

Build 15 replaces subscriptions with explicit reads of Vehicle `05.00` units (`C1F`), status (`C01`), pressure (`C02`) and temperature (`C09`). Manager limits transmit permission by function. The [reader](../native/manager/most_reader.h) must constrain the operation and payload. The [decoder](../native/manager/tyres.h) requires fresh prerequisites, validates corners separately and expires each report after 3.5 seconds.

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

SupraPro currently schedules eleven individual engine reads across pages, starting at most 20 per second with a pause after replies. [SupraLink's page targets](https://github.com/kchan438/supralink/blob/v0.1.0-beta.9/native/supralink/README.md#L48-L69) include 20 ms for the Overview group and 50 ms for AFR on MOST. Actual gaps depend on response time and competing work. Preserve background monitoring, trace continuity and speed checks when prioritising visible readings.

Reuse the [group parser](https://github.com/kchan438/supralink/blob/v0.1.0-beta.9/native/supralink/collector.c#L128-L201) and [fallback logic](https://github.com/kchan438/supralink/blob/v0.1.0-beta.9/native/supralink/collector.c#L903-L946) behind Manager's existing lease. Validate exact lengths and ordered identifiers before publishing. Measure median and worst-case gaps against the individual baseline before expanding the engine allowlist.

See also [upstream pedal semantics](https://github.com/kchan438/supralink/blob/v0.1.0-beta.9/native/supralink/README.md#L11), [fuel sources](https://github.com/kchan438/supralink/blob/v0.1.0-beta.9/native/supralink/README.md#L141-L153) and [related telemetry projects](telemetry-sources.md).
