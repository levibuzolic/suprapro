# Build 25 parked checks

Keep the parking brake applied, close other diagnostic dashboards and start with the engine off. No driving or gear changes are required. Stop on any battery warning. If iDrive is already awake with ignition off, optionally note the initial Signals count. Do the main checks with ignition on.

Use **Overview** as the opening page, **Auto** for Engine requests and **Standard** for Diagnostics. If Manager consumes the first turn, follow the highlighted name. With **Health reports → Local**, no photos are needed for telemetry. Note any visual or controller problems separately. Keep any vehicle identifiers out of shared images.

## Feed comparison

1. Keep **Manager → Auto** as the baseline. Repeat the same cold launch and warm return with fixed page dwell. Check first usable boost, RPM, speed, accelerator and oil pressure on Overview. Record gaps separately from initially absent events. Feeds should not claim fresh values from unchanged startup files.
2. Only on an approved setup with the same permissions and a verified baseline, compare **Manager → Trial** separately. Check actual route, successful groups, rejects, age, longest gaps and fallback. Stop on contention or an unexpected route. Restore Auto after comparison. Do not run multiple dashboards together.
3. Check direct MOST separately where supported. Inspect cost and recovery counters if replies slow naturally. Use synthetic tests for induced delays, contradictory speed, malformed responses and rejection. Keep Travel off for feed comparisons.
4. Check return from another app in both directions. Verify no dashboard keeps a competing diagnostic session. No new permission should appear.

## Motion and boost

1. Check the boost setting. Expect 15 PSI on a fresh configuration. An existing selection such as 30 PSI should persist. With the 15 PSI preset, switch boost units and check the endpoints of −0.3 and 1.0 bar, then −30 and 100 kPa. Restore the previous selection.
2. On Feeds, note the first paired acceleration count and age after launch and on reopening. A stationary car may send no changes. If updates pause, compare Vector with Feeds. Look for a grey HELD marker after 250 ms, no marker after one second and a fresh red point when paired readings resume. Check that the blue history survives a gap. Check frame pacing and Trace labels. Leave dynamic range and direction checks to synthetic replay while parked.
3. On Fuel, record Boost and Manifold together with ignition on and engine off if available. Repeat at steady idle during the outdoor session below. Record units and any missing readings. Compare the difference between the channels across both states before considering a source change.

## Connection and dashboard rates

1. With the head unit already awake and Manager selected, launch SupraPro. Check the status at bottom left. **Waiting for engine** means there has been no fresh engine sample. Tyres and iDrive events can still arrive. Check Feeds and Tyres independently. No need to force a sleep cycle.
2. During a later parked session outdoors with the engine running, keep Overview visible for at least 60 seconds after **DME connected** appears. Press the dial and turn right three times to Health. The bottom strip should say **Overview** and show four engine sample rates. If a signal has fewer than two usable readings on the same visit, expect a dash.
3. Press to return. Turn left twice from Overview to Fuel, stay for 30 seconds, then turn left to Cooling for another 30 seconds. Reopen Health. The strip should now say **Cooling**. The file keeps both dashboards separately. Check AFR on Signals and pump feedback on Cooling. Some readings may remain unavailable at idle.
4. If engine data naturally stops while the display is still on, check for **Reconnecting** after expiry and look for continuing tyre reports. Recovery should be automatic when fresh engine samples resume. Exit with Back to save the report.

## Separate background coverage check

1. Keep **Engine connection → Manager**. Check this last setting after upgrading. Existing choices persist. Engine requests Auto or Single uses individual reads in Manager mode.
2. Leave **Overview** open for 60 seconds after readings appear. Press for Feeds, turn right twice to **Session** and compare boost and RPM gaps with the previous build. Turn right once more to **Health**. Check **Cooling & fuel** and the untested count before visiting those dashboards. A slow connection can defer some or all background checks.
3. Return to Feeds and turn left once to **Tyres**. Watch for 60 seconds. Check for **CDS · iDrive units · Configured** or a valid C1F row. If an update pauses, check that **Held** keeps the readings visible, then returns to **Fresh** when reports resume. Each report expires independently after 30 seconds. Compare all four wheels with the factory display in equivalent units. Missing or invalid status still suppresses readings.
4. Exit with Back to finalise the report. Check background attempts, AFR and pump counters, gateway counts, per-signal rates, maximum gaps and tyre metadata. Use a separate launch for the main dashboards so the first report isolates background coverage. No need to switch routes unless investigating a failure.

## Tyre discovery

If accessory mode is already available, compare stock SupraLink Overview and SupraPro **one at a time**. If possible use a fresh SupraLink launch with **Options → Developers options → Diagnostic connection → MOST only** selected instead of Auto, then restore the original setting. Auto can use Ethernet wheel records. A relay click alone does not identify a wake request. Note the mode and whether all eight fields appear. Close SupraLink before starting SupraPro.

On SupraPro press on Overview for Feeds, then turn left to Tyres. Wait ten seconds. Repeat with ignition on. A local health report captures the discovery outcome. With reports disabled, note the header, Requests, Sent, Failed and all four counts.

- **Gateway unavailable** with two failures is expected on Manager 0.43 when only a gateway is registered. Repeating the same launch cannot add host support.
- **Gateway sent** means Manager accepted a request. Check Pressure and Temperature separately from Units and Status. Missing metadata keeps the wheels blank.
- **Vehicle absent**, **Other instance** or **No usable address** means there is no eligible destination. Updating gateway support alone cannot resolve a missing service.
- **Sent** uses the standard ring route. Check all four rows for fresh reports.

## Main dashboards

1. From Overview, turn left once for **Drive**. Check elapsed time and which peaks appear. Leave it running while testing other pages. A stationary car may have no paired G events.
2. Left again for **Fuel**. Wait 15 seconds. Check manifold pressure, rail actual and target, pre-throttle and fuel temperature. Record any timeout or rejection code. AFR and lambda may both be absent with the engine off.
3. Left again for **Cooling**. Wait 15 seconds. Note radiator outlet, fan request, pump speed, target and current. Zero can be a valid reading. Speed and target are raw.
4. Left once more for **Vector**. Check the left panel shows drive peaks. On **Grip** look for speed, and on **Apex** check oil pressure, intake and gearbox temperatures. Return to Drive to confirm elapsed time continued.

## Diagnostics

Press the dial from any dashboard to enter **Feeds**. Count the following turns from Feeds.

1. **Signals**, right once. Note the fresh count, last request time, bottom-left status and AFR state. If all readings are absent, wait 15 seconds on this page and check again.
2. **Session**, right twice. Photograph the Auto, Fallback or Single status and group counters before resetting. Press once to reset timing statistics and wait 30 seconds. Compare boost, RPM and oil pressure gaps, misses and AFR out-of-range count. Fallback remains active across a counter reset.
3. **Health**, right three times. Look for **Saved locally**. Counts represent distinct measurements seen since launch. A write failure or missing folder should be noted before leaving.
4. **Tyres**, left once. Wait ten seconds and check the header plus all four rows. Requests counts messages queued to Manager. Sent counts Manager handoffs, Failed indicates local or relay errors and Other source counts messages from a different address. Check whether counts increase after engine data returns.
5. Press on Tyres to return to the dashboard. Confirm Drive peaks survived the Session reset. Exit with Back to finalise the [private report](HEALTH.md). Collect the latest and previous files before launching a third time.

For an optional direct MOST comparison select **Engine connection → Most** and **Engine requests → Single**. Restore Manager afterwards. Skip Manual and Travel this round.
