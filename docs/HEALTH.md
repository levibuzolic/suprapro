# Local telemetry reports

In build 26 press the dial, select **Diagnostics**, then turn left once from **Sources** to **Health**. This page tracks counts and timing. [Telemetry recordings](INSTALL.md#record-and-export) are separate, optional files containing driver and sensor values.

![Simulated Health page](gallery/manager/live-health.png)

## One-minute parked check

Start the [guided test](parked-test.md) from Driving with **Health reports** set to **Local**. Use [the desktop reader](PULL-CHECK.md) to fetch only `suprapro-check.tsv`. This dedicated snapshot survives routine launches. Starting another check replaces it. The app stages a private file and renames it at the start, phase changes and finish. A sudden shutdown may leave a running checkpoint. A normal end of the check can precede app exit, so read `check.result` independently of the launch exit flag.

Daily runs for 12 seconds, Sport and Track for six each, Cooling and Fuel for 15 each and Tyres for six. Input counts distinguish the whole launch from optional tilt and turn events during the check. Each phase counts frames, longest frame interval, exchanges by route, busy responses and successful decodes. Primary coverage uses the page's configured core set plus the extra fields on Cooling and Fuel. The reader names each missing primary field and the number of affected frames. Tyres distinguishes complete from fresh sets and names individual corners. Whole-launch counters include first usable diagnostic receipt times, source selection and expiry. Clocks are relative. No raw values, identifiers, locations or diagnostic payloads are added.

The check uses the existing polling policy and selected transport. It never starts brake tests, switches vehicle settings or enables telemetry recording. A foreground reset or gap over 500 ms interrupts it. A separate writer handles file I/O. Disabling reports prevents new checks and retains previously saved files.

## Ordinary launch reports

1. Leave **Health reports** set to **Local** in Manager. Launch SupraPro normally. Manager’s installation check and the separate demo never start recording.
2. Use the [parked checklist](parked-test.md). Leave Daily open for a minute with Manager selected. A responsive gateway may have time to sample Cooling and Fuel automatically. For any untested readings, visit the corresponding page for 15 seconds.
3. Check Health for **Saved locally**. A snapshot is due five seconds after launch, then every 30 seconds between reads. Dismiss any overlay, then press Back to exit and attempt a final save. A forced stop or power loss can leave only an earlier snapshot. Wait for the app to stop before collecting. Do not start more than one further recorded session before collecting.
4. Collect the two files from Manager's private app data directory, supplied as `NBT_DATA_DIR`. Use an authorised local connection. No connection details, credentials or vehicle files belong in this repository.

SupraPro writes **suprapro-health.tsv** for the latest recorded launch and **suprapro-previous.tsv** for the preceding one. It writes a temporary file in the same directory before renaming. A clean exit sets `ended=1`. An interrupted launch may never replace the previous file, so confirm duration and page coverage before attributing a report to a test. Manager preserves app data through ordinary updates.

Choose **Off** before launch to stop saving. This leaves existing reports in place. The Health page still counts in memory. Resetting Session clears its performance comparison only. Report counters cover the launch. Drive peaks reset on a foreground interruption.

## Analyse on a computer

Use Python 3 with a privately stored copy. No external dependencies or network access are required.

```sh
python3 tools/health.py /path/to/suprapro-health.tsv
python3 tools/health.py /path/to/suprapro-previous.tsv --json
```

The [analyser](../tools/health.py) validates the version, record structure, timing, totals and 64 KiB size bound. It reports availability, successful sample rate, change counts, response latency, longest gaps, rejections, timeouts and next checks. Compare the Auto and Single sessions under similar conditions. A missing response alone does not establish that a sensor is unsupported.

## Build 26 link health

**Gaps** counts transitions from at least one fresh core engine reading to none. **Recovered** counts returns to usable data. No match, invalid and late samples are counted separately. The lower panel shows four per-signal engine rates for the named dashboard. The small footer Hz figure instead counts valid diagnostic replies in the trailing second. One successful group contributes one reply.

The analyser supports all 21 pages. In JSON, **Sources** retains the key `feeds` so earlier files remain comparable. **Source selection by frame** counts engine, CDS and missing choices separately from new samples. A frame count cannot establish a sensor update rate.

## Build 23 per-screen rates

The Health strip names the dashboard used for the rate comparison. It shows valid engine samples per second for boost, RPM, accelerator and oil pressure. Pedal here measures the diagnostic request, even when the visible bar uses the faster iDrive feed. None of these rates measures display frames per second.

For each visited screen the analyser includes time on screen, sample rates and longest gaps. JSON stores the results under `pages`. Intervals run between valid request starts in the same visit. Leaving and returning never joins two visits into one interval. A request spanning a page change counts in the overall report only. Time before the first sample or after the last is excluded from Hz. A pause between two valid readings on the same screen does count. Use the time on screen and sample totals alongside the rate. A dash means no measurable interval. Session reset leaves this launch history intact.

## Build 22 engine coverage

The Health header covers the 21 engine measurements since launch. A measurement with at least one valid sample counts as observed, even if later samples fail. The three remaining counts also appear in the local analysis and JSON.

- **Untested** means no individual attempt was recorded.
- **Unavailable** means the attempts produced no usable reading. This can be temporary. Check the reason before drawing conclusions. Rejection 0x31 alone leaves support uncertain.
- **Unsupported** means every attempt returned service rejection 0x11 in this session. Older reports with multiple rejections only recorded the last code, so they cannot establish this.

The four background counters track requests, valid responses and idle opportunities deferred for timing or cooldown. One pump feedback response supplies two measurements. A missing current byte value (0xFF) counts separately from an invalid feedback length. AFR range failures distinguish zero, all ones and other values below or above range. They do not establish the meaning of those codes. Length errors have separate counters.

## Interpreting the results

- **Signals seen** counts distinct valid measurements since launch. Signals shows current freshness for the eleven core engine values. The display also tracks when the fresh count drops to zero after a successful reading and when it recovers.
- **Samples** counts measurements. A valid grouped response produces three measurements. A pump reply can supply two. A failed group counts as one group miss and contributes no individual samples. MOST counters record transport activity, so totals can differ. A send may already be acknowledged when Back cancels a pending read.
- **Hz** uses intervals between the first and last valid samples. Time off a detail page contributes to gaps. A steady value can be entirely normal. Count changes are checks for activity, not calibration. A repeated zero gear code cannot verify gear selection.
- **Failures** separate lease contention, link loss, no destination, Manager permission errors, missing send acknowledgements, absent or unmatched replies, negative response codes and invalid values. An out-of-range AFR is different from a missing response.
- **Tyres** separates requests, Manager handoffs, source mismatches, four report counts and eight individually usable wheel measurements. A send acknowledgement does not prove the wheel data arrived. A wheel reading may be cached.
- **Privacy** — the report contains aggregate counters, elapsed timings, time on pages and diagnostic status codes. It excludes raw sensor values, exact wall-clock timestamps, speed history, locations, VINs, packet payloads and keys. No automatic upload occurs. Keep collected files and generated JSON outside source control.

## Offline verification

`./tools/build-manager.sh --live --check-gallery` runs the real polling worker with a synthetic Manager, verifies disabled reporting, file rotation, permissions and both files against the parser. `./tools/test-host.sh` checks malformed and incomplete inputs and diagnostic interpretations.

## Vehicle discovery

Build 18 classifies each decoded registry snapshot once. In priority order, the counters under `most.` are `vehicle_ring`, `vehicle_gateway`, `vehicle_unusable` (zero or broadcast), `vehicle_other_instance` and `vehicle_missing`. They count snapshots over a launch, so several categories can appear. No addresses are recorded. Zero registry updates means discovery was never observed. Older reports cannot distinguish these cases.

Compare the selected routes with `most.tyre_no_destination`, `most.tyre_sent` and the four `tyres.` report counts. A gateway send can succeed while Units or Status never arrive. Counts include unusable replies. Even a decoded wheel reading may be cached by the car.

## Engine transport

Build 19 adds `diag.*` counters for Manager engine reads. `fallback_enabled` and `manager_only` identify the requested mode. `available` indicates SDK channel initialisation. `switched` records a handoff during fallback. Manager is the default from build 20.

Compare `requests`, `gateway`, `most`, `no_route` and `busy` with `valid_gateway` and `valid_most`. A route alone can accompany a timeout or negative reply. Valid counts require a decoded sample before display-age checks. Gateway covers HSFZ and DoIP. The app cannot force one transport. Direct MOST request counters exclude Manager engine reads. Wheel reports always use the Vehicle service.

## Build 20 comparison

`diag.gaps_under_50ms` counts Manager request starts less than 50 ms apart. `diag.min_gap_ms` is the shortest observed interval between starts. Compare actual boost, RPM, pedal and pressure rates and gaps across similar sessions. A short minimum gap alone cannot establish a sustained sample rate.

`tyres.units` still counts C1F reports. `tyres.cds_units` counts iDrive configuration events including invalid ones. `tyres.cds_active` and `tyres.status_fresh` reflect conditions at capture. `tyres.wheels_seen` counts distinct usable fields across the session. Confirm each corner against iDrive even if all eight appear.

## Build 21 tyre report gaps

`tyres.status_fresh` retains the 3.5-second threshold. `tyres.status_available` includes usable status through 30 seconds. The `tyres.status_gap_ms`, `tyres.units_gap_ms`, `tyres.pressure_gap_ms` and `tyres.temperature_gap_ms` metrics measure the longest interval between successive reports of each kind, including unusable reports. A zero can mean fewer than two reports. Gaps exclude the time before the first and after the last report. Build 26 also excludes gaps across foreground resets. Wheel sensors can update less frequently than the messages carrying their values.

## Build 25 source selection and groups

For `feed.accelerator`, `feed.rpm` and `feed.speed`, the suffixes `.engine_frames`, `.cds_frames` and `.missing_frames` count selections when building the dashboard snapshot, including snapshots made on service pages. These counts describe availability at draw time. The bare feed counter still counts observed valid events. Rendering one event repeatedly does not create samples. `.max_age_ms` is the oldest selected age from engine request start or first local event observation. No pedal values, road speeds or raw packets are stored.

`group.gateway_trial` records opt-in. Compare `group.success` and `group.failed` with `diag.requests` and per-field refresh. A successful group is one transaction with three fields. `group.slow` counts transitions to singles on cost, `group.recovered` counts successful direct MOST returns after cooldown and `group.rerouted` counts discarded trial groups labelled MOST. `group.fallback` records the latest fallback state. A zero success count can mean the gateway never qualified.
