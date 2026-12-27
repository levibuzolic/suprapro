# SupraPro build 14 · Parked checks

Keep the car secured on level ground with the parking brake applied and the engine off. Keep power stable during installation. Complete the update before changing ignition state. If iDrive sleeps, skip the remaining off checks. Stop if a battery warning appears. No driving or engine start is needed.

## Ignition off, iDrive still awake

1. Launch SupraPro. Try one turn and then a second. Note if the first turn is consumed. Sideways tilt no longer changes the page.
2. Press for **Feeds**, then turn right once to **Manual**. Record the starting clutch and gear codes or Waiting. Grey values are the last observed events.
3. On **Signals**, note the fresh count. On **Tyres**, note which report counts are nonzero. Zero counts are useful baseline results. Skip Travel in this state.

## Ignition on, engine off

1. Reopen SupraPro to start fresh counters. On **Manual**, slowly press and release the clutch. Record released, fully pressed, range and distinct levels. Few levels suggest a switch.
2. With the vehicle secured, foot brake applied and clutch fully depressed, compare the raw gear code with the lever position in neutral, first and second. Pause briefly in each. Skip any position that resists. Return to neutral before releasing the clutch. Record the codes even if the tentative labels look wrong. No change while stationary is useful information.
3. On **Feeds**, compare brake released and lightly applied with the parking brake still set. On **Signals**, record fresh count and AFR state. Check the Session AFR out-of-range count before exiting. Do not start the engine just to obtain AFR.
4. On **Travel**, if speed is fresh and zero, press once to start the optional test. Note the full status, sample count and range. Press again or leave to stop. A failed test stays stopped until relaunch.
5. On **Tyres**, note Units, Status, Pressure and Temperature counts and states. Check Grip for matching wheel values. Do not drive to wake the sensors for this test.

Press Back to exit. Restore the usual parked state. Share just the readings, without vehicle identifiers or raw logs.
