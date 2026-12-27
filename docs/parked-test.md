# SupraPro Parked checks

Keep the car secured on level ground with the parking brake applied and the engine off. Keep power stable during installation. Complete the update before changing ignition state. If iDrive sleeps, skip the remaining off checks. Stop if a battery warning appears. No driving or engine start is needed.

## Ignition off, iDrive still awake

1. Launch SupraPro. Try one turn and then a second. Note if the first turn is consumed. Sideways tilt no longer changes the page.
2. Press for **Feeds**, then turn left twice to **Tyres**. Note any counts while the head unit remains awake. Skip this baseline if the ignition is already on.

## Ignition on, engine off

Press the dial on a dashboard to open **Feeds**. All data page offsets below start there.

1. **Tyres** (left twice). After ten seconds, record the four counts, ages, states and wheel values. Check whether counts increase and ages reset. On builds after 15, include the header. **Requests** counts Gets queued to Manager, **Sent** counts handoffs to the MOST server, **Failed** counts local or relay errors, and **Other source** counts messages rejected by the source check. A successful send does not guarantee a reply. If Signals recovers, revisit Tyres and compare totals. A current report may contain cached wheel data.
2. Press on Tyres to return to the dashboard. **Grip** is two turns right from Overview. Compare all four pressure and temperature pairs with Tyres.
3. Press for **Feeds**. Compare raw brake contact with the pedal released and lightly applied. Keep the parking brake set.
4. **Signals** (right twice). Note the fresh count, lower-left status, last request time and exact AFR state. If there are no fresh readings, note whether the status changes after 15 seconds in the same session.
5. **Session** (one more turn right). Press once to reset statistics. Wait 30 seconds and record AFR, boost and RPM, including out-of-range replies.

Skip gear selection and the optional Travel test. Press Back to exit. Share only readings without vehicle identifiers.
