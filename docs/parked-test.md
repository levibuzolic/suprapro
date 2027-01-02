# Build 26 parked checks

Use a supported, authorised installation with stable battery support, the parking brake applied and other diagnostic dashboards closed. Begin with the engine off. Stop on any power warning, unexpected requests, control conflict or lost OEM display. No driving, gear changes or induced vehicle faults are needed. Keep files and photos private.

## One minute in the car

1. Use **Local** health reports and the usual **Manager** connection. Leave recording and stints off. Open Daily, Sport or Track. Give the engine feed a few seconds to settle.
2. Press the controller, turn left one click from Return, select **Parked check / 60 sec** and stay parked. The timer visits six pages automatically. Optionally tilt vertically once and turn once. Back or another press cancels.
3. Wait for **Report saved**. Remember just the run number. Back exits the app. [Retrieve the check](PULL-CHECK.md) before starting another one. A stopped or interrupted report is useful too. If saving failed, the file may be older or partial.

![Simulated check in progress](gallery/manager/live-check.png)

No need to transcribe readings. A missing or stale road speed, fewer than two recent zero replies or an indication of movement prevents the check from starting or continuing. The report records the last stationary decision. Never move the car to test the guard.

## Optional follow-up only

Use the sections below for specific gaps. A dashboard report cannot establish physical accuracy, display legibility, OEM control handoff, actual coexistence or removable storage behaviour. A completed timer does not certify individual sensors.

Start with **Daily**, **Manager**, **Auto**, **Standard** diagnostics and **Local** health reports. Note the firmware, Manager version, build number and saved choices. Follow the highlighted page if Manager consumes the first turn. [Controls and settings](INSTALL.md#build-26-controls) · [Expected frames](gallery/manager/README.md#live-overview-fixtures)

## Startup and handoff

1. Check the app identity, signer, build and unchanged grants. An update should retain supported settings and existing private data. Confirm the default page if an old opening preference was removed.
2. Turn through **Daily → Sport → Track** and back. Press for Actions. Verify Return, Back, Diagnostics and Review. Tilt vertically once per layout change. Test Change layout via Actions as well. Switch pages, then confirm the previous selection returns. Check both Sport strips, the 30-second bars and their reset on resume. Back should dismiss an overlay before exiting a page. Check OEM input after exit.
3. Check the footer for ETH, MOST, CDS, valid replies per second and build number. Compare **Waiting for engine**, **DME connected** and **Reconnecting** with actual signal ages. iDrive and tyre events can arrive independently.
4. On a normal foreground return, verify no hidden turn or push takes effect. Expect fresh evidence before readings, motion history or parked actions return. Verify that a previously active stint or recording does not restart. Test another dashboard only after fully exiting SupraPro.

## Feed comparison

1. In a separate parked session, compare cold launch and warm return with the same page dwell. On **Sport**, note time to first usable boost, RPM, intake, AFR and accelerator. On **Track**, check oil pressure. Compare only like-for-like sessions.
2. Open **Actions → Diagnostics → Sources**. Compare the selected source and age with DME and last CDS. A steady pedal may pause. Look for Held, Reset, Invalid, partial axes and unknown brake codes. Repeated file reads must not add events.
3. In **Signals**, inspect individual engine failures and AFR. In **Health**, compare untested, unavailable and unsupported counts. A later parked run outdoors at steady idle can show which readings require a running engine.
4. For background coverage, leave Daily open for 60 seconds after useful engine replies, then check Health before opening Cooling or Fuel. Compare the four named rates with **Review → Session**. Use **Reset session** and confirm Health remains intact. Exit and collect the [report](HEALTH.md) before another comparison.
5. Compare **Manager → Trial** only on an approved setup. Check actual route, group counts, response time, longest gaps and fallback. Stop on contention. Test direct MOST separately where supported. Keep Travel off during comparisons. Restore Manager and Auto.

## Motion, cooling and fuel

- On **Review → Vector**, look for a hollow HELD marker after 250 ms and no current point after one second. A stationary car may send no changes. Check Trace and Drive peaks. Use synthetic replay for dynamic checks.
- Check the 15 PSI preset against −0.3 to 1.0 bar and −30 to 100 kPa, then restore saved units.
- Allow 15 seconds each on **Cooling** and **Fuel**. Check radiator, fan, pump speed, target and current. Speed and target are raw. Compare boost with manifold pressure under the same conditions, then rail actual and target, pre-throttle and fuel temperatures. Record timeouts or rejections separately.

## Tyres

In Diagnostics, turn to **Tyres**. Compare all four wheels in equivalent units with the factory display. Watch for 60 seconds. Check Units or an iDrive CDS configuration, Status, Pressure and Temperature. A report can be held after 3.5 seconds and expires after 30 seconds. Missing status suppresses measurements.

- **Gateway unavailable** with two failures can occur when Manager 0.43 declines off-ring requests.
- **Gateway sent** means Manager accepted a request. Verify the reports arrived. **Sent** uses the ring route.
- **Vehicle absent**, **Other instance** or **No usable address** means there is no eligible destination.

## Stints and recording

1. On **Track**, choose **Start stint**, then **End stint**. After 15 seconds of fresh zero-speed evidence check **Open Pit** and **Close Pit**. A stint alone should never create a recording.
2. With consent, test [recording](INSTALL.md#record-and-export). Cancel the first prompt, reopen it and start. Verify the red timer across groups. Mark an event, stop and wait for completion. Note the slot. Test a normal interruption separately.
3. Stop the app. Validate a private desktop copy and inspect duration, markers, stop reason and drops. Preserve originals. Compare the aggregate health files separately. Collect both before a third reporting launch rotates them.
4. Keep storage exhaustion, malformed replies, contradictory speeds and queued-message bursts in offline tests. The optional [brake travel test](SUPRAPRO.md#brake-travel-test) requires direct MOST and a separate approved parked check.
