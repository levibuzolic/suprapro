# Offline SupraPro replay

Inspect recorded **decoded** samples at specific times without connecting to the car. This Mac tool uses the same telemetry history, expiry rules and software renderer as SupraPro. It does not capture data or start the worker. Each PNG carries an amber **REPLAY** label with the elapsed time.

Prepare the [Manager build dependencies](SUPRAPRO.md) once with `./tools/build-manager.sh --live`. Then, from the repo root, run the fully synthetic example offline.

```sh
./tools/replay.sh native/manager/replay/example.csv 800 1200 1825 1826 2500 4800
open build/replay/overview-800.png build/replay/signals-1200.png
```

Each selected millisecond produces `overview-<ms>.png`, `sprint-<ms>.png`, `session-<ms>.png` and `signals-<ms>.png` in `build/replay/` at 1280 × 480. Repeating a time overwrites all four files. At 800 ms all eleven channels are available. By 1200 ms RPM has been rejected. Boost expires between 1825 and 1826 ms. At 2500 ms the gateway is busy. Five temperatures and speed are still fresh. A MOST reply restores boost at 4800 ms.

## Local CSV

Keep private inputs under ignored `local-inputs/` and derived PNGs in ignored `build/replay/`. Never commit them. The checked-in [example](../native/manager/replay/example.csv) is synthetic.

```csv
sent_ms,received_ms,signal,value,route
0,25,boost_psi,12.5,gateway
75,100,rpm,3000,gateway
150,450,oil_c,94,most
```

Use one row per completed request in chronological order. Times are non-negative elapsed milliseconds on the same clock. Requests cannot overlap. Samples become visible at receipt and age from request start. Use 50 ms between starts and at least 20 ms after each response for standard cadence. For build 20 fast gateway samples allow at least 25 ms between starts and 8 ms after a reply. The replay consumes the supplied timestamps without rescheduling. It models the engine pedal reading only. The iDrive feeds are outside this CSV format. Use `gateway` or `most` for the route.

The signal column accepts `boost_psi`, `rpm`, `pedal_pct`, `afr`, `speed_kmh`, `oil_psi`, `oil_c`, `coolant_c`, `gearbox_c`, `intake_c` and `outside_c`. For a failed request use `invalid`, `out_of_range`, `bad_length`, `rejected`, `busy`, `no_match` or `timeout` in place of the numerical value. Missing signals remain unavailable. No interpolation fills gaps.

## AFR recovery

The [synthetic AFR sequence](../native/manager/replay/afr.csv) isolates one channel. It supplies decoded outcomes directly to the renderer and session counters. It does not simulate the transport or identify the cause of a real vehicle fault.

```sh
./tools/replay.sh native/manager/replay/afr.csv 275 525 775 5825 12850 19900 24975 25950 25951
```

Compare Signals and Overview. An out-of-range response at 275 ms clears the number until the next valid response at 525 ms. Bad length, rejection, unmatched replies and timeout each have their own label. The final reading arrives at 24975 ms and stays fresh through 25950 ms, exactly one second after the request started. At 25951 ms it expires.

## Verification

After rendering once, run `build/manager/venv/bin/python -B native/manager/replay/test_replay.py`. The tests compare synthetic output to the live gallery, verify response and expiry boundaries, and reject malformed data. In another worktree, set `MANAGER_BUILD` to the absolute path of a prepared `build/manager` directory and use that directory’s Python for the tests.
