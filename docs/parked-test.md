# Build 19 parked checks

Keep the parking brake applied, close other diagnostic dashboards and leave the engine off. No driving or gear changes are required. Stop on any battery warning. If iDrive is already awake with ignition off, optionally note the initial Signals count. Do the main checks with ignition on.

Use **Overview** as the opening page, **Auto** for Engine requests and **Standard** for Diagnostics. If Manager consumes the first turn, follow the highlighted name. With **Health reports → Local**, no photos are needed for telemetry. Note any visual or controller problems separately. Keep any vehicle identifiers out of shared images.

## Two launches for engine and tyre comparison

1. In SupraPro settings select **Engine connection → Fallback** and **Engine requests → Single**. Launch and check Signals for 30 seconds, then Tyres for ten seconds. If direct MOST stays healthy, fallback may never activate. Leave with Back.
2. Set **Engine connection → Manager**, relaunch under the same ignition conditions and repeat. Check Cooling and Fuel while readings are fresh. Verify Health shows a local save and exit with Back.
3. Collect both reports before another launch. Compare `diag.switched`, `diag.valid_gateway`, `diag.valid_most`, engine gaps and the four tyre counts. Manager may choose MOST. Only valid gateway samples demonstrate decoded Ethernet data. Tyre readings use MOST on both launches.
4. Restore **Engine connection → Most** and **Engine requests → Auto** for the remaining dashboard checks. The Session grouping fallback is independent of connection fallback.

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

For a comparison, stop SupraPro, select **Engine requests → Single** in Manager and repeat the 30-second Session check under the same conditions. Restore Auto afterwards. Skip Manual and Travel this round.
