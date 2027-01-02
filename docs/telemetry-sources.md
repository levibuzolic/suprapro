# Where the dashboard readings come from

A property in [Manager 0.43’s car data catalogue](https://github.com/NBTFoundry/manager/blob/v0.43.0/docs/car-data-properties.tsv) describes a message format. Availability, units and update rates still need checking on each firmware. The table below separates the candidate feeds from what a dashboard can safely infer.

| Reading | Candidate source | What to check |
| --- | --- | --- |
| RPM and speed | `engine.RPMSpeed` and `driving.speedActual` | Compare fresh events with the corresponding engine readings before switching display units. Use newer fresh diagnostics when available. |
| Accelerator | `driving.acceleratorPedal` → `acceleratorPedal.position` | Display percentage. A held pedal can produce no changes. Rereading the same sequence does not establish freshness. |
| Brake | `driving.brakeContact` | Compare released, lightly pressed and firmly pressed while parked. Keep a contact indicator until the range and resolution are established. |
| G-meter | `driving.acceleration` → `lateral`, `longitudinal` | Check each axis independently, reject the unavailable value 65535 and break the trail across gaps. Verify direction separately from magnitude. |
| Tyres | Factory Vehicle service on MOST | `sensors.tirePressureWarning` gives a warning status only. Each wheel needs actual pressure and temperature data. |

## Build 25 source selection

At launch the app records any pre-existing sequences for all seven dashboard properties. Registration events at sequence zero or one are baselines. No initial reading appears until a later event, so a steady control can remain unavailable. A rollback invalidates a scalar until its sequence advances beyond the earlier high-water mark or a new foreground baseline is established. Motion alone can rebase at registration, with a break in the trail.

Each frame compares the last valid event observation and the engine request start. Both are local monotonic times. The bridge provides no physical acquisition time. Signals describes diagnostic freshness and failures. Sources compares the current engine reading with the last valid CDS event. The newer sample wins for RPM, accelerator and speed. An equally timed valid engine reading wins a tie. Expiry never revives an older sample. Invalid and Reset describe the state of the event feed. A fresh movement indication still vetoes Travel until its original expiry even if followed by malformed data.

## Build 26 Sources and status strip

Open **Actions → Diagnostics → Sources**. The selected column follows the same resolver as the dashboard. Ages are milliseconds. Road speed here uses km/h. **Held** shows a previous CDS value for comparison, **One axis** means the combined acceleration is unavailable, and **Raw only** means the brake code has no trusted switch interpretation. A zero versus a positive speed triggers a movement conflict indication.

The bottom-right strip shows ETH for the Manager gateway, MOST for diagnostic and vehicle reports, and CDS for iDrive events. A green dot means recent usable data, an outline means idle or waiting, and an amber dash indicates a lapse or reset. One current feed cannot establish freshness of every reading. Hz counts valid engine diagnostic exchanges in the past second on the current route. It excludes wheel notifications and CDS events. The final field is the build identifier.

On a foreground reset the app baselines all seven dashboard properties again. If a file is missing, the first successful read becomes its baseline. The app clears live axes, the trail and wheel validity, re-reads unit configuration, and discards queued MOST measurements before accepting new reports. Lifetime counters remain available in [Health](HEALTH.md).

## What other dashboards do

[SupraLink’s pedal subscriptions](https://github.com/kchan438/supralink/blob/948d32ef07e16903e1889323652a98a76102d06c/native/supralink/cds_pedals.h) request 50 ms change notifications and an initial sample. [BimmerGestalt’s CDS catalogue](https://bimmergestalt.github.io/BMWConnectedAnalysis/cds/) lists brake contact as a percentage, but [SupraLink flags its resolution as unverified](https://github.com/kchan438/supralink/blob/948d32ef07e16903e1889323652a98a76102d06c/native/supralink/README.md#L13-L19). Neither establishes hydraulic pressure. SupraLink [discards the initial acceleration notification](https://github.com/kchan438/supralink/blob/948d32ef07e16903e1889323652a98a76102d06c/native/supralink/cds_acceleration.h) because it can be cached. Its [decoder](https://github.com/kchan438/supralink/blob/948d32ef07e16903e1889323652a98a76102d06c/native/supralink/cds_percent.h) treats each axis as m/s² and divides by 9.80665 for g on T24081I.

[iDriveDeck’s full-screen gauges](https://github.com/inotbarnacle/iDriveDeck/blob/0524df2431029d205ae686bb273a58102f708480/source/docs/MOST.md) prefer fresh diagnostic data and use Car Data Service (CDS) as a fallback. [BoostDeck’s worker](https://github.com/inotbarnacle/iDriveDeck/blob/0524df2431029d205ae686bb273a58102f708480/source/native/src/workers/boost_deck_worker.c) publishes individual MOST results as they arrive. For SupraPro, compare event timing against the independent diagnostic readings on Signals. Faster display updates alone cannot improve the sampling rate of boost, oil pressure or AFR.

## Experimental per-wheel data

[SupraLink’s factory worker](https://github.com/kchan438/supralink/blob/948d32ef07e16903e1889323652a98a76102d06c/native/supralink/factory_tire_worker.c) requests four properties once per second on Vehicle `05.00`. [Its decoder](https://github.com/kchan438/supralink/blob/948d32ef07e16903e1889323652a98a76102d06c/native/supralink/factory_tires.h) requires valid units (`C1F`) and status (`C01`) before accepting pressure (`C02`) or temperature (`C09`). Values arrive in display units in front-left, front-right, rear-left, rear-right order. The worker expires reports after 3.5 seconds. A fresh report may still contain cached sensor values.

[Build 15](supralink-comparison.md) replaces notifications with four explicit Get requests at most once per second on the engine worker. It checks the Vehicle source against the registry and clears wheel data on route changes or link loss.

Build 13 requested [Manager’s host-managed notifications](https://github.com/NBTFoundry/manager/blob/v0.43.0/docs/most-bridge.md#host-managed-subscriptions) for only those four functions. This requires separate signed receive and subscription permissions. It allows no additional app sends. Notifications may omit initial or unchanged readings, unlike SupraLink’s periodic requests. Measure delivery before choosing an expiry policy. The [existing MOST reader](../native/manager/most_reader.h) separates notifications from diagnostic replies on one socket. Offline tests cover interleaved replies, missing units, invalid status, individual wheel errors and unit changes. The [decoder](../native/manager/tyres.h) keeps valid reports for up to 30 seconds in build 21. Reports older than 3.5 seconds are marked Held on Tyres.

[SupraLink’s other route](https://github.com/kchan438/supralink/blob/948d32ef07e16903e1889323652a98a76102d06c/native/supralink/README.md#L141-L144) uses Ethernet diagnostics (HSFZ) after verifying the stability controller identity. Its wheel records include position and reception counters. Its brake signal measures pedal **travel in millimetres**. Neither is part of SupraPro’s eleven engine queries. Keep that route separate from dashboard layout changes.

## Brake contact and travel

On NBTevo_T23235J, raw brake contact changed from 16 at rest to 0 after releasing the parking brake. A light press gave 3, followed by 19 and 23. Build 12 recognises 0 and 16 as released, and provisionally recognises 1, 3, 19 and 23 as applied. These may be flags. No particular bit is assumed to identify the parking brake. Other codes remain visible on Sources but show as unavailable on dashboards. These observations do not establish a scale for pedal travel or pressure.

The [SupraLink diagnostic table](https://github.com/kchan438/supralink/blob/948d32ef07e16903e1889323652a98a76102d06c/native/supralink/README.md#L142-L143) describes a separate measurement. The opt-in [parked test](SUPRAPRO.md#brake-travel-test) tries those two reads through Manager’s existing MOST route. Only a matching DSC identity permits the second read. The returned first signed word in an eight-byte record is scaled by 0.01 mm. The transport and compatibility need validation per vehicle.

## Six-speed manual

Manager exposes `driving.clutchPedal.position` as a nested integer under the `driving.clutchPedal` subscription, and `driving.gear` as an integer gear code. The [BMW CDS catalogue](https://bimmergestalt.github.io/BMWConnectedAnalysis/cds/) suggests 0–100 for the clutch and gear codes 1 for neutral, 2 for reverse and 4–9 for first through sixth. Its mapping also includes Park. Those labels remain tentative. Gear zero means the reading is unavailable. A stream of zeroes does not confirm neutral. The clutch display uses switch states for 0 and 1 and only shows the 0–100 scale when a larger valid value appears. It retains the last eight changed gear codes and counts distinct valid clutch levels for the current launch. An unchanged code can be held even while the transmission is engaged. Use the [parked checklist](parked-test.md) to compare with actual lever positions.

## Acceleration startup and gaps

[Manager’s publisher](https://github.com/NBTFoundry/manager/blob/72193693a120409bcd68359314d6bdaf4d50f7f7/plugin/car_data.cpp#L100-L150) subscribes to changes and requests an initial value. Its per-property sequence starts over when a slot is discarded. The app reads the latest file, without a source timestamp. Previously a restart at sequence 1 after 870 left the display waiting for 871. Motion can restart at sequence zero or one. A return straight to the former high-water mark is ignored. An advancing low sequence can begin a new trail. It also checks for a file before rendering. If none was readable, a first observation above 1 can already include changes beyond the registration event. Repeated reads never refresh a sample.

[AAIdrive](https://github.com/BimmerGestalt/AAIdrive/blob/cc81d8e44563fa3fcd60ffe7f8be32c6e5a63940/app/src/main/java/me/hufman/androidautoidrive/cds/CDSMetrics.kt) also uses the two acceleration fields and filters unavailable axes independently. The Manager catalogue above provides no verified second paired source. Speed alone cannot recover lateral acceleration. A quiet change feed and a stalled subscription can look identical. The hollow marker indicates the last position only. These offline cases do not establish the cause of a particular vehicle dropout.

## Boost and manifold pressure

The [DME decoder](../native/telemetry/dashboard.h) converts both 4205 (Boost) and 4A2D (Manifold) from a two-byte unsigned reading using `(raw / 12800 − 1.013) × 14.5038` PSI, rejecting 65535. A raw 6400 yields −7.44 PSI. The fixed reference can shift zero relative to local atmospheric pressure. The [synthetic reply](gallery/manager/live-vacuum.png) verifies the signed display path. It cannot establish sensor location or vacuum on a particular car. Compare both existing channels on Fuel during the [parked checks](parked-test.md) before changing the primary source. Their update rates differ.
