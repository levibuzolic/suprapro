# SupraPro on NBT Manager

[Installation and controls](INSTALL.md) · [Manager gallery](gallery/manager/README.md) · [Mac preview](../desktop/README.md) · [Offline replay](REPLAY.md)

## Application identities

| | SupraPro Demo | SupraPro |
| --- | --- | --- |
| App ID | `suprapro` | `suprapro-live` |
| Compatibility family | `suprapro-evo-1` | `suprapro-live-evo-1` |
| Payload | Runner module | Standalone QNX executable |
| Data | Simulated drive, eight layouts | Eleven engine readings, iDrive accelerator position, four pages |
| Bridge | Display, runner, controller | Display, controller, restricted MOST, read-only pedal data |

Both use [Manager’s app bridge](https://github.com/NBTFoundry/manager/blob/v0.43.0/docs/app-bridge.md). The default build produces the demo. Pass `--live` for SupraPro. Build 8 renamed SupraPro Live to SupraPro and the simulation to SupraPro Demo. The existing IDs stay unchanged for upgrades. Each app has its own update sequence. Neither replaces the original SupraLink plugin.

## Build on Apple Silicon

Install Xcode Command Line Tools, Git, Python 3 with venv, and GNU Make 4.3 or newer (`brew install make` provides `gmake`). Run the following command from the checkout root.

```sh
./tools/build-manager.sh --check-gallery
```

The first build fetches the [SDK pinned by Manager 0.43.0](https://github.com/NBTFoundry/manager/blob/v0.43.0/sdk.ref), its submodules, its checksum-pinned NBT toolchain, Pillow and [IBM Plex Sans Condensed SemiBold](https://github.com/google/fonts/tree/e727fafe8e8a5d518972286d9763a32fdfbe2b91/ofl/ibmplexsanscondensed). The OFL font provides tabular digits. All downloaded files, generated masks, host tests and ARM outputs stay under `build/manager`. Subsequent builds reuse the local inputs.

The host tests exercise all pages at two timestamps, deterministic replay, hot, stale and absent data, and mixed units. The gallery uses a one-second snapshot. The SDK checks the linked [ARM module](https://github.com/NBTFoundry/sdk/blob/1f5d80e9dbb338fc4f04b935178fa97714adef05/docs/native-apps.md) at `build/manager/suprapro.so`. This is an input to packaging. Do not copy it into a plugin directory. The Mac and Manager presentations use different text and graphics backends. Only the layout and simulation are shared.

## Local signing and updates

A private installation uses [Manager developer keys](https://github.com/NBTFoundry/manager/blob/v0.43.0/PROTOCOL.md#developer-keys). No publisher account or public listing is required for this route. Manager binds an app to the signer of its first install. A trusted developer key can sign other new apps too. Only enrol a key you control. Removing trust leaves installed apps in place and blocks their future updates until the same key is trusted again.

Keep the RSA-3072 private key outside the checkout at `~/.local/share/SupraPro/signing/developer.pem` with owner-only permissions. Keep an encrypted backup separate from the computer. Do not regenerate it for routine builds or put it in a phone transfer folder. Packaging also needs OpenSSL and zstd.

```sh
# First use only. Refuse to overwrite an existing signing key.
(
  set -eu
  umask 077
  dir="$HOME/.local/share/SupraPro/signing"
  mkdir -p "$dir"
  set -C
  openssl genpkey -algorithm RSA -pkeyopt rsa_keygen_bits:3072 > "$dir/developer.pem"
)

# For an existing key, skip generation and run only the desired package command.
# Examples for a new installation. Increase the sequence for each update.
./tools/package-manager.sh 15
./tools/package-manager.sh --live 15
```

The command rebuilds, checks the gallery, runs the [0.43.0 packager](https://github.com/NBTFoundry/manager/blob/v0.43.0/tools/package.py), and verifies the signature, manifest, digests, exact executable and presentation assets. It prints the package SHA-256 and the first 16 hex digits of the public key fingerprint. Only `SupraPro.pem` (public) and `SupraPro-demo-<sequence>.nbt` belong in `build/manager/transfer-<sequence>/`. A rebuild can produce a new digest because each package has a fresh package ID.

### Check a package without signing

```sh
./tools/package-manager.sh --check 15
./tools/package-manager.sh --check --live 15
```

Both checks run the host tests, compare the gallery and build the ARM payload. The pinned packager assembles the assets and manifest in a temporary directory. The check examines the signature request and stops before signing. No developer key is needed and no transfer folder is created. Use `python3 -B native/manager/test_package.py` for just the identity, permission and inventory tests.

Both apps use one SupraPro icon. `./tools/package-manager.sh --live 15` signs SupraPro version `build-15` with the local developer key and verifies the signed package. It writes `build/manager/transfer-live-15/SupraPro-15.nbt` and the public PEM. Check the exact app name, signer and permissions before any transfer. Packaging has no vehicle access.

## Parked tests

Follow the [installation guide](INSTALL.md) to pair, install and launch. If testing SupraPro Demo, check for a simulation label on all eight pages, clean edges, smooth animation and controller input. Back should restore normal iDrive input. If you have another dashboard installed, exit it before starting SupraPro. Keep vehicle notes and logs private.

## Live dashboard

```sh
./tools/build-manager.sh --live --check-gallery
```

This builds **SupraPro** at `build/manager/suprapro-live`, an unsigned ARM QNX executable with eight dashboards and six diagnostics pages. Turn the dial to switch pages and press Back to exit. It runs the host tests with the real SDK diagnostics client and synthetic replies over a local Unix socket pair. [All twenty fixture frames](gallery/manager/README.md#live-overview-fixtures) carry a host-only simulation label. The build does no signing, installation or vehicle I/O. The default packaging command still targets only the demo.

The [descriptor](../native/manager/live.args) retains the app ID `suprapro-live`. The first build used Manager’s diagnostics bridge with `12:read`. Since build 2, the [Manager MOST bridge](https://github.com/NBTFoundry/manager/blob/v0.43.0/docs/most-bridge.md) permits `rx:06.F0.050,tx:06.F0.050,ctl:06.F0`. Manager enforces the function boundary and its review includes command transmission. SupraPro limits requests to read-only engine data and the opt-in parked DSC test.

Build 10 expands the read-only [car-data bridge](https://github.com/NBTFoundry/manager/blob/v0.43.0/docs/app-bridge.md#6-car-data-capability-car-data-bridge-16) from the accelerator in build 9 to [five iDrive feeds](telemetry-sources.md). Dashboards prefer accelerator and RPM events for 250 ms and road speed for 1,250 ms, then use fresh engine samples if available. Brake contact expires after one second and only indicates on or off. Build 13 also listens for four factory tyre reports through MOST. No additional engine requests are made.

Feeds counts valid events seen by the display, so events between frames can be missed. Age starts when the app observes a new sequence. Held values remain visible for comparison on Feeds only. The first acceleration event may be cached and is ignored. The five-second G trail requires two valid axes and clears on gaps over 250 ms. Trace retains eight seconds of observations, including gaps. Changing pages keeps both histories running. **Signals and Session describe MOST only.**

The [reader](../native/manager/most_reader.h) reuses SupraLink’s [tunnel framing](../native/telemetry/most_proto.c) and [scalar decoders](../native/telemetry/dashboard.h). Normal polling uses eleven fixed single-identifier DME reads, service `0x22` and ECU `0x12`. It acquires the same cooperative diagnostic lease as stock around each request. Use Back to exit fully before opening another dashboard. Health checks never start the reader. The live app never substitutes simulated data for missing signals.

Since build 3, the reader accepts outer routing and padding variations while checking the inner routine, ECU, identifier, payload width and decoded value. The first sixteen request summaries log transport status and match counts without sensor values. A synthetic reply can reproduce a build 2 timeout. That alone cannot identify why a particular vehicle request timed out.

<a id="live-5-parked-checks"></a>

### Recovery checks after build 15

Run the [parked checklist](parked-test.md) with ignition on. A temporary MOST communication loss invalidates wheel data but retains the registered source for the next link-up. A detach forgets the source. Check the Tyres header and all four rows before and after any natural interruption. Do not force a restart.

A busy gateway yields for 300 ms and preserves samples only until their normal expiry. Timeouts back off the affected identifier for five seconds without an extra two-second global pause. Channel errors allow two retries at least two seconds apart. Access refusal or cancellation still stops the engine worker immediately. If the Manager descriptor remains closed, exit and relaunch the app.

### Build 15 parked checks

Use the [ignition off and on checklist](parked-test.md). Start with [direct tyre reads](supralink-comparison.md). Run `./tools/test-tyre-route.sh` after preparing the pinned Manager checkout to compare both permission policies offline. Check the [permissions](INSTALL.md#install-your-package) before approving an update. Keep the parking brake applied throughout testing.

- **Tyres** — Press the dial on any dashboard, then turn left twice. Check counts, ages and states on Units, Status, Pressure and Temperature. Waiting means no report was seen. An expired or incomplete set can leave dashes. Compare available readings to the factory display. The 3.5 second limit measures report age, not the age of the sensor measurement.
- **Layout and units** — In Manager, stop SupraPro and set Overview panel to tyres. Change Tyre pressure independently of boost and oil. Relaunch and compare Overview, Grip, Apex, Vector and Tyres. The default panel remains speed.
- **Brake** — Compare raw contact on Feeds to the dashboard indicator. From Feeds turn left once to Travel. Only if desired, run the [parked test](#brake-travel-test) and note the full status, sample count and range.

For the rest of the dashboard, use these regression checks.


1. Close other diagnostic dashboards. Turn through all eight screens and confirm that the dial wraps from Vector to Overview. Check Grip and Sprint for the G trail. Stationary inputs may produce few events. Check Trace for separate boost, accelerator and brake histories. Missing inputs should leave gaps.
2. Press the dial to open **Feeds**. Check the five sample counts and ages. Compare the raw brake value when released and applied. Check both G axes at the top. Record any **One axis** or **Waiting** states. Fresh RPM and accelerator events should appear on dashboards when available. Keep the car stationary. Do not expect to validate speed or cornering accuracy here.
3. Turn to **Signals**. Check the fresh count, route and the exact air–fuel ratio state. Note whether the engine is running. If AFR comes back, check that Overview replaces the dash with a reading.
4. On **Session**, press the controller once after connection settles. Wait 30 seconds and compare AFR with RPM and boost. Valid is the percentage of completed attempts that returned a usable value within its lifetime. Missed counts all other attempts. Gap is the time between the last two successful request starts. Max is the longest request duration, including failures. A valid reply can still expire before the next one. Use Signals for current freshness.
5. Turn to Feeds or Signals and press to return to the previous dashboard. Turn between **Overview** and **Sprint**. Check speed, RPM, pedal, boost and its rolling 30-second peak. Observe the accelerator bar separately from the diagnostic gap on Session. Check that both pages clear unavailable readings. Check legibility at native resolution.
6. Exit with Back. With SupraPro stopped, use OPTION on its entry in Manager. Change the opening page and one unit, then relaunch twice to check persistence. Restore the preferred choices afterwards.

Manager stores choices for temperature (°C or °F), speed (km/h or mph), boost and oil pressure (independently PSI, bar or kPa), scale maximum (20, 25, 30 or 40 PSI) and opening page. Defaults are °C, km/h, PSI for both pressures, −15 to 30 PSI and Overview. Scale limits are display settings only. Session counters run on all pages in memory and reset on exit. Pressing on Session only resets counters and elapsed time. These features add no requests or permissions.

### Brake travel test

With the vehicle parked, open Feeds and turn left to **Travel**. Press to start only with a fresh zero speed from the engine diagnostics. The test adds one request per second at most on the same worker. It checks the DSC identity once, then reads pedal travel in millimetres only on the exact known match. See [sources and limitations](telemetry-sources.md). Compare the minimum and maximum against the raw brake switch reading. No pedal calibration is stored.

Press again or leave Travel to stop. Expired speed, nonzero speed, an unsuccessful check, a failed read or 30 seconds also end the test. Relaunch to repeat. Build 12 reports the failure stage, including a rejection code or unexpected byte count when available. No response can mean the MOST route cannot reach DSC. Engine telemetry continues independently of that result.

### First dial turn

Manager 0.43 can start without an absolute dial position. Its [decoder](https://github.com/NBTFoundry/manager/blob/v0.43.0/src/most/controller_feed.cpp#L95-L110) consumes the first position as a baseline. SupraPro cannot infer the missing direction. The tilt shortcut was removed because it did not fix the first rotary step. A reliable fix needs Manager to obtain the previous physical position before the first turn. Run `./tools/test-controller.sh` after packaging to reproduce both launch paths with the pinned Manager and SDK sources.

### Reading the diagnostics

Turn to **Signals** to check which channels are fresh. Age starts at the request, including the wait for the reply. Expired readings have passed their limit. Readings that fail validation stay hidden. A dash on Signals means there is no sample to age. The last request label gives the route and response time reported for that request alone. No extra requests are made for this screen.

Since build 4, Signals distinguishes the following outcomes. These are observations of the last request for the channel. They do not establish a sensor fault.

| State | Observation |
| --- | --- |
| Out of range | Correct response shape, but the scalar decoder rejected the value. For AFR the measured lambda must be between 0.5 and 2.0. |
| Bad length | The matched identifier returned an unexpected number of bytes. |
| Rejected | A negative response arrived for the requested service. |
| Timeout | The exchange did not complete before the deadline. |
| No match | Reports arrived but none matched the pending request before the deadline. |
| Expired | The last valid sample exceeded the age limit. |

Compare the [synthetic AFR example](gallery/manager/live-afr.png) with the observed state. Keep engine state and the stock app comparison in the private vehicle notes. A simulated failure shows how the UI behaves, without identifying the cause of a real missing value.

Only one request runs at a time. Since build 8, the earliest next request is `max(sent + 50 ms, received + 20 ms)`. This keeps request starts at least 50 ms apart and reserves at least 20 ms after a reply. Earlier builds waited 50 ms after every response. Each channel still respects its own minimum interval. It asks for each signal once, then prioritises the largest fraction of lifetime used. The total response time of the last eleven completed exchanges sets a lower bound on the scheduling weights so a slow route still gets to the temperatures. The display always uses the original expiry limits. A failed read delays that channel for five seconds, except for a correctly framed AFR reply outside the accepted range. Since build 4, SupraPro keeps that channel on its normal schedule (250 ms minimum between requests). A transport error delays all reads by at least two seconds. A missing channel or permission refusal stops polling.

| Maximum age | Signals |
| --- | --- |
| 1 second | Boost, RPM, accelerator, air–fuel ratio |
| 2 seconds | Speed, oil pressure |
| 5 seconds | Engine oil, coolant, gearbox, intake and outside temperatures |

The 30-second marker uses only observed boost samples and hides when boost expires. The original boost decoder subtracts a fixed 1.013 bar reference. Treat all values and warnings as unverified on this firmware. A separately authorised parked test would need to check gateway contention with other diagnostic dashboards closed, signal availability, scale, latency, shutdown and recovery. Keep vehicle observations in the companion project.


### Offline timing checks

The host test simulates two minutes per fixed reply delay, checking the display every 50 ms after a ten-second warm-up. The table compares MOST request gaps before and after the build 8 pacing change. The maximum shown applies to both the pedal and AFR in these runs. The final column counts frames with all eleven readings fresh under the new pacing. These figures exclude the separate iDrive pedal feed and do not predict response times in the car.

| Reply delay | Earlier max gap | Build 8 max gap | All fresh frames |
| --- | --- | --- | --- |
| 25 ms | 525 ms | 400 ms | 2200 / 2200 |
| 50 ms | 600 ms | 490 ms | 2201 / 2201 |
| 75 ms | 750 ms | 570 ms | 2202 / 2202 |
| 100 ms | 1050 ms | 840 ms | 2200 / 2200 |
| 150 ms | 1600 ms | 1360 ms | 51 / 2200 |
| 300 ms | 3500 ms | 3200 ms | 0 / 2200 |

A slow route can still miss peaks and leave gaps. During the parked test, check the route and how often readings expire before drawing conclusions from a peak. Verify that Back returns control to Manager and that the other installed dashboards still open separately.
