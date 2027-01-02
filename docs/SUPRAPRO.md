# SupraPro on NBT Manager

[Installation and controls](INSTALL.md) · [Manager gallery](gallery/manager/README.md) · [Mac preview](../desktop/README.md) · [Offline replay](REPLAY.md)

## Application identities

| | SupraPro Demo | SupraPro |
| --- | --- | --- |
| App ID | `suprapro` | `suprapro-live` |
| Compatibility family | `suprapro-evo-1` | `suprapro-live-evo-1` |
| Payload | Runner module | Manager-launched QNX executable |
| Data | Simulated drive, eight layouts | Three driving pages, diagnostics and review, eleven core and nine extra engine identifiers |
| Bridge | Display, runner, controller | Display, controller, restricted MOST, eight read-only iDrive properties, engine read access |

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
./tools/package-manager.sh 26
./tools/package-manager.sh --live 26
```

The command rebuilds, checks the gallery, runs the [0.43.0 packager](https://github.com/NBTFoundry/manager/blob/v0.43.0/tools/package.py), and verifies the signature, manifest, digests, exact executable and presentation assets. It prints the package SHA-256 and the first 16 hex digits of the public key fingerprint. Only `SupraPro.pem` (public) and `SupraPro-demo-<sequence>.nbt` belong in `build/manager/transfer-<sequence>/`. A rebuild can produce a new digest because each package has a fresh package ID.

### Check a package without signing

```sh
./tools/package-manager.sh --check 26
./tools/package-manager.sh --check --live 26
```

Both checks run the host tests, compare the gallery and build the ARM payload. The pinned packager assembles the assets and manifest in a temporary directory. The check examines the signature request and stops before signing. No developer key is needed and no transfer folder is created. Use `python3 -B native/manager/test_package.py` for just the identity, permission and inventory tests.

Both apps use one SupraPro icon. `./tools/package-manager.sh --live 26` signs SupraPro version `build-26` with the local developer key and verifies the signed package. It writes `build/manager/transfer-live-26/SupraPro-26.nbt` and the public PEM. Check the exact app name, signer and permissions before any transfer. Packaging has no vehicle access.

## Parked tests

Follow the [installation guide](INSTALL.md) to pair, install and launch. If testing SupraPro Demo, check for a simulation label on all eight pages, clean edges, smooth animation and controller input. Back should restore normal iDrive input. If you have another dashboard installed, exit it before starting SupraPro. Keep vehicle notes and logs private.

## Live dashboard

```sh
./tools/build-manager.sh --live --check-gallery
```

This builds **SupraPro** at `build/manager/suprapro-live`, an unsigned ARM QNX executable for NBT Manager. See [build 26 controls](INSTALL.md#build-26-controls) for the 21 pages and Actions menu. It runs the host tests with the real SDK diagnostics client and synthetic replies over a local Unix socket pair. [The gallery frames](gallery/manager/README.md#live-overview-fixtures) carry a host-only simulation label. The build does no signing, installation or vehicle I/O. The default packaging command still targets only the demo.

The [descriptor](../native/manager/live.args) retains the app ID `suprapro-live`. The first build used Manager’s diagnostics bridge with `12:read`. Since build 2, the [Manager MOST bridge](https://github.com/NBTFoundry/manager/blob/v0.43.0/docs/most-bridge.md) permits `rx:06.F0.050,tx:06.F0.050,ctl:06.F0`. Manager enforces the function boundary and its review includes command transmission. SupraPro limits requests to read-only engine data and the opt-in parked DSC test.

Build 10 expands the read-only [car-data bridge](https://github.com/NBTFoundry/manager/blob/v0.43.0/docs/app-bridge.md#6-car-data-capability-car-data-bridge-16) from the accelerator in build 9 to [five iDrive feeds](telemetry-sources.md). Accelerator and RPM events expire after 250 ms and road speed after 1,250 ms. Build 25 compares event age with engine data. Brake contact expires after one second and only indicates on or off. Build 13 also listens for four factory tyre reports through MOST. No additional engine requests are made.

Sources counts valid events seen by the display, so events between frames can be missed. Age starts when the app observes a new sequence. Sources retains the last values for comparison. The [acceleration baseline](telemetry-sources.md#acceleration-startup-and-gaps) excludes cached data. The five-second G trail requires two valid axes and clears on gaps over 250 ms. Trace retains eight seconds of observations, including gaps. Changing pages keeps both histories running. Signals and Session describe diagnostic reads. Sources shows which feed won for each reading.

The [reader](../native/manager/most_reader.h) reuses SupraLink’s [tunnel framing](../native/telemetry/most_proto.c) and [scalar decoders](../native/telemetry/dashboard.h). Normal polling uses eleven core DME identifiers, service `0x22` and ECU `0x12`. It acquires the same cooperative diagnostic lease as stock around each request. Use Back to exit fully before opening another dashboard. Health checks never start the reader. The live app never substitutes simulated data for missing signals.

Since build 3, the reader accepts outer routing and padding variations while checking the inner routine, ECU, identifier, payload width and decoded value. Build 17 replaces per-request console summaries with [local aggregate reports](HEALTH.md). A synthetic reply can reproduce a build 2 timeout. That alone cannot identify why a particular vehicle request timed out.

<a id="live-5-parked-checks"></a>

### Build 26 controls and recording

- [x] **Layouts** default to Dials. Vertical tilt or Actions → Change layout cycles Dials and Tiles for each driving page. Choices last until app exit. Pit uses the Track choice. The driving pages leave speed to the instrument cluster. The speed poll retains its startup deadline for motion checks.
- [x] **History** stores the latest valid or missing dashboard state per half-second for 30 seconds, shared across layouts, without adding requests. Resume resets it. Minimum plot spans are 12 °C for temperatures and 4 for AFR. Oil pressure starts at zero with a minimum display range of 90 PSI. The Daily oil dial spans 0–150 °C or 0–300 °F. The Track pressure dial spans 0–90 PSI, 0–6 bar or 0–600 kPa. The number remains visible beyond the sweep. These are display scales only.
- [x] **Driving** groups Daily, Sport and Track. **Diagnostics** includes Sources, Signals, Cooling, Fuel, Tyres and Health. **Review** retains the earlier layouts and Session. **Extended** adds Parked tests. See [all controls](INSTALL.md#build-26-controls).
- [x] Keep the existing app identity and bridge grants. The status strip shows ETH, MOST, CDS, replies per second and the packaged build sequence. An unsigned development build may show `dev`.
- [x] On return to the foreground, invalidate live samples, clear motion history and stationary evidence, and end any active recording or stint. Rebaseline iDrive files and discard queued pre-return MOST measurements. Retain launch health counters.
- [x] Add the opt-in [60-second parked check](parked-test.md) with per-page coverage, stationary evidence, controller events, private checkpoints and [single-file SSH retrieval](PULL-CHECK.md). Hardware verification is pending.
- [ ] Verify dashboard handoff, first input, source timing, storage limits and file retrieval on a supported head unit in one [parked session](parked-test.md). Host tests and package checks establish no vehicle compatibility.

### Recording files

[Start and stop from Actions](INSTALL.md#record-and-export). The [recorder](../native/manager/recording.h) uses a bounded queue and a separate writer. It observes existing reads and driver markers without changing polling. Keep raw files and CSV private. They include driver inputs and speed. [Health reports](HEALTH.md) contain aggregates only.

There are eight numbered slots and a shared 16 MiB limit for recordings, including unfinished files. The writer checks for a 128 MiB free-space reserve. Existing files are never rotated out. A session can end early on quota, interruption or a frame gap over 500 ms. Only closed `.spr` files are export candidates. A readable file can still have dropped rows or an interrupted ending.

Run the [desktop tool](../native/manager/recordings.py) from the repository root with Python 3. Use `py -3` on Windows if appropriate. Replace example paths with private locations outside this checkout.

```sh
python3 native/manager/recordings.py inspect /path/to/suprapro-1.spr
python3 native/manager/recordings.py csv /path/to/suprapro-1.spr /path/to/new.csv
python3 native/manager/recordings.py pull --help
```

For **pull**, stop SupraPro first. Use an already authorised desktop connection and a verified IPv4 host, user and app data directory ending in `/data/suprapro-live`. Supply a dedicated known-hosts file with one independently verified matching host key, a slot from 1 to 8, an existing private destination directory and an explicit transport. SSH uses OpenSSH in batch mode. SFTP requires Paramiko and an authorised agent. The tool validates the recording and verifies the local copy. It leaves the remote file in place.

`import` makes a checked copy of a local file. `usb` writes a verified bundle to a drive mounted on the **desktop**. Neither reads a USB device in the car. Inspect the resulting `.spr` before relying on it. No automatic deletion or phone server is included.

### Recovery checks after build 15

Run the [parked checklist](parked-test.md) with ignition on. A temporary MOST communication loss invalidates wheel data but retains the registered source for the next link-up. A detach forgets the source. Check the Tyres header and all four rows before and after any natural interruption. Do not force a restart.

A busy gateway yields for 300 ms and preserves samples only until their normal expiry. Timeouts back off the affected identifier for five seconds without an extra two-second global pause. Channel errors allow two retries at least two seconds apart. Access refusal or cancellation still stops the engine worker immediately. If the Manager descriptor remains closed, exit and relaunch the app.

### Build 25 feed reliability

The default stays **Manager → Auto** with individual requests. No new permissions, identifiers, workers or background probes. Package validation preserves earlier descriptors and requires the additional **Trial** option from sequence 25.

- [x] Bring up key gauges first during the initial scan. Page changes cannot reset the scan, bypass backoff or postpone the original speed turn. Once seen, each instrument follows the regular scheduler.
- [x] Compare first observed iDrive event time with engine request start for pedal, speed and RPM. Ties favour a usable engine sample. Do not promote an older reading when a newer one expires. See [source rules](telemetry-sources.md).
- [x] Require two fresh, distinct zero-speed replies for Travel. A recent positive iDrive speed blocks or stops it. This check cannot establish that the car is parked.
- [x] On direct MOST Auto, keep a hard stop for a failed group. Three consecutive costly valid groups instead start a 15 s cooldown. Relearn all three single costs on normal turns. Compare against three times the median cost of five other valid core singles when available. Double the delay after an expensive retry up to 120 s. A good group restores the initial delay. No immediate retry.
- [x] **Manager → Trial** allows only the existing boost, RPM and oil-pressure group on an ordinary boost turn. First require fast gateway pacing and successful quick singles for all three. Manager retains ownership and chooses the actual route. Validate the entire 13-byte reply and route before publishing. Discard a group that comes back via MOST. Failures disable grouping for the launch. A slow reply over 30 ms drops fast pacing and requires new single evidence. Three consecutive slow groups end the trial. The 500 ms group limit leaves ordinary single timeouts unchanged.
- [ ] Verify actual timings and coexistence on a bench and then in an authorised [parked comparison](parked-test.md). Keep Trial off outside that comparison. Check [local source and timing counters](HEALTH.md) before choosing a default.

With synthetic 100 ms Manager replies and 50 ms display frames, the first frame with the five priority Overview readings together improved from 1,550 to 600 ms. On Sprint the three key readings improved from 1,550 to 350 ms. Cooling and Fuel also brought their priority core readings up earlier, but in a 110 s warm window all eleven core values were fresh together on 1,339 versus 1,375 frames on Cooling and 63 versus 69 on Fuel. Check per-field gaps separately. This host model cannot predict in-car performance.

### Build 24 display and acceleration checks

The default 15 PSI preset uses round endpoints in each unit. The range is −5 to 15 PSI, −0.3 to 1.0 bar or −30 to 100 kPa. Manager also offers 20, 25, 30 and 40 PSI maxima and honours saved choices. These higher maxima keep their physical values in all units. The arc stops at either limit while the number retains the measured value. Trace scales each analogue row independently over eight seconds, including zero and excluding missing samples.

G plots start at 1.0 g and expand in 0.5 g steps for the five-second trail. Vector also fits the full drive peak, so the blue area, red trail and signed bars share one scale. Its left panel lists five maxima since launch. A grey hollow marker labelled HELD lasts from 251 to 1,000 ms after a valid pair. Live numbers and peak collection stop at 250 ms.

No new permissions or diagnostic requests. The [combined parked checks](parked-test.md) cover acceleration startup and recovery, pressure comparison and saved settings. On-car event cadence, axis signs and frame timing remain unverified.

### Build 23 connection and refresh rates

The footer shows **Waiting for engine** before the first usable engine reading, **DME connected** while any engine reading is fresh and **Reconnecting** once they all expire. These are data states. They cannot tell whether the engine is running or why the ECU stopped responding. Explicit access, gateway and channel errors remain visible. Signals shows individual failures.

Manager keeps the normal two-second core request budget. Two consecutive core timeouts add one second of rest, then further timeouts add two seconds each. A valid reply after repeated timeouts releases the affected channels for normal scheduling. There is no special wake or keep-alive command. Manager mode services tyre messages and iDrive events in the display loop even while a diagnostic request is pending. Direct MOST keeps one worker for its shared socket.

Health shows four diagnostic sample rates for the last dashboard. The [local report](HEALTH.md) includes each visited page. No changes to grants, installation identity or settings. The next [parked check](parked-test.md) covers recovery, independent tyre reports, sustained rates, AFR and pump readings.

### Build 22 background readings

With Manager on a responsive gateway, SupraPro aims to check all nine extra identifiers within a minute and revisit each after at least 45 seconds. The ten readings include separate pump speed and current from a shared reply. A visible Cooling or Fuel page keeps its normal schedule. Core and visible requests take priority. If no suitable gap opens, the background check waits. Direct MOST and the opt-in Travel test never perform background reads.

The worker sends at most one background request per second. A gateway timeout is a requested budget. Manager can take longer during retries or route changes, so an in-flight read can still delay a foreground sample. Slow or failed reads suspend background checks for at least 15 seconds. See [Health](HEALTH.md) for interpreting coverage.

### Build 21 tyre display

The [parked check](parked-test.md) compares the Tyres page with the factory display. No grants or request rates changed. Valid pressure, temperature, direct units and status reports can support display for 30 seconds each. The Tyres page distinguishes **Fresh** (up to 3.5 seconds) from **Held**. A new pressure report cannot refresh the age of a temperature or status report. Matching iDrive and direct unit sources can hand over without clearing valid samples. Explicit errors, invalid corners, incompatible units, source changes and link loss still withdraw affected readings immediately.

### Build 20 Manager polling and tyres

Manager is the default for new installs. Check **Engine connection** after updating because Manager retains saved settings. The host chooses Ethernet or MOST. With four valid gateway readings taking 30 ms or less, the worker can start a request every 25 ms, leaving at least 8 ms after each reply. Only one request is outstanding. Slower replies, transport errors and MOST restore standard pacing. An out-of-range AFR response alone cannot activate fast polling. Fast mode prioritises overdue channels while preserving individual intervals and expiry checks.

With fixed 17 ms simulated replies the worker test measured 34.03 requests/s and 9.16 Hz boost versus 20 requests/s and 3.44 Hz previously. At 50 ms the schedules matched. In the car use [local reports](HEALTH.md) to compare actual sample gaps and timeouts.

The additional read-only `vehicle.units` permission supplies iDrive configuration. Manager lists the same NewCurrentUnitsStatusExt service for [CDS](https://github.com/NBTFoundry/manager/blob/v0.57.1/docs/car-data-properties.tsv#L258) and [C1F](https://github.com/NBTFoundry/manager/blob/v0.57.1/docs/most-functions.tsv#L86). We infer the shared pressure and temperature codes from [SupraLink's decoding](https://github.com/kchan438/supralink/blob/v0.1.0-beta.9/native/supralink/factory_tires.h#L65-L79). Verify these against iDrive during the [parked test](parked-test.md). Fresh factory unit reports take priority. CDS settings persist between change events within a launch. Build 20 used a 3.5-second expiry. Build 21 extends the display window as described above. Display preferences only affect output conversion.

### Build 19 engine connection

In build 19 **Engine connection** defaulted to direct MOST. Fallback hands engine reads to Manager if the direct channel is lost or after five unsuccessful core single requests with timeouts or routing failures. An engine rejection proves a reply arrived. The app never holds its direct diagnostic lease during a [Manager diagnostics request](https://github.com/NBTFoundry/manager/blob/v0.43.0/docs/diag-bridge.md). Manager owns that lease and chooses Ethernet or MOST. The switch lasts until exit. Select Manager to exercise this path immediately during the [parked comparison](parked-test.md).

The new signed grant is `12:read`. SupraPro sends only service `22` for existing engine identifiers through this channel. In build 19, Manager mode uses singles and disables the DSC travel test. Tyres continue through the independent Vehicle MOST route. No Ethernet wheel reads, ignition commands or keep-awake requests are added. The grant is required at install time even when direct MOST is selected.

### Build 18 tyre discovery

The [combined checklist](parked-test.md) adds an accessory-mode comparison. Permissions and signing identity are unchanged. Ring routes still request all four properties. For a registered off-ring Vehicle service, only pressure and temperature are requested, at most once per second each. A destination or permission refusal stops those requests until the route changes or the app restarts. See [source comparison and regression tests](supralink-comparison.md#vehicle-discovery) and [report interpretation](HEALTH.md#vehicle-discovery). Verify the actual registry outcome and delivery of all four properties before judging wheel support.

### Build 17 parked checks

Use the [combined checklist](parked-test.md). The [latest gallery](gallery/manager/README.md#live-overview-fixtures) uses synthetic data. The extra identifiers and grouped reads still need vehicle verification.

- **Drive** records peaks from fresh dashboard observations until a foreground reset. The 72 sectors in Vector preserve maximum combined G by direction. These depend on the two iDrive axes. On Session, **Actions → Reset session** clears request statistics only. Back and relaunch clears drive history.
- **Auto** in build 17 begins with individual requests. After valid boost, RPM and oil pressure samples it tries the three together on a boost turn. A successful group must echo all identifiers in order, with exact lengths and valid values. All three measurements use the same timestamp. A failed group, or three consecutive groups costing at least 90% of separate reads, switches to individual requests for that launch. The group deadline is 500 ms. Session shows the mode, successful groups and misses. A failed group adds one miss without publishing partial readings. Choose Single in Manager to disable grouping.
- **Cooling** requests radiator outlet temperature, requested fan percentage, turbo pump feedback and target. Feedback supplies speed and current. Speed and target are raw until their scale is verified.
- **Fuel** requests manifold pressure, actual and requested fuel rail pressure, pre-throttle temperature and fuel temperature. Rail pressures use the oil pressure unit. Boost and manifold use the boost unit. Each rail reading has its own age. Lambda comes from the same validated measurement as AFR.
- **Polling** uses the existing MOST function and lease. The [detail allowlist](../native/manager/auxiliary.h) is separate from the core schedule. Foreground detail requests run on the matching page after a valid regular read, at most five per second with a 500 ms deadline. A request already in flight may finish after a page turn. Manifold and rail readings expire after two seconds, others after five. Requests rejected with NRC 0x31 or 0x11 are skipped for the rest of the launch. Other invalid replies back off for 15 seconds. The core freshness total stays out of eleven.
- **Controls** and units are in the [installation guide](INSTALL.md). Tyres are optional on Overview. Grip uses speed, Apex uses oil pressure and temperatures, and Vector displays directional peaks. Build 26 moves Session into Review and Manual and Travel into Parked tests.

### Brake travel test

Select **Most** and **Extended** with the app stopped. Relaunch while parked. After two distinct fresh engine zero-speed readings and no recent iDrive movement indication, select **Actions → Parked tests**, turn to **Travel** and select **Actions → Start brake test**. Manager engine routing disables the test. The test adds one request per second at most on the same worker. It checks the DSC identity once, then reads pedal travel in millimetres only on the exact known match. See [sources and limitations](telemetry-sources.md). Compare the minimum and maximum against the raw brake switch reading. No pedal calibration is stored.

Choose **Actions → Stop test** or leave Travel to stop. Expired speed, nonzero speed, an unsuccessful check, a failed read or 30 seconds also end the test. Relaunch to repeat. Build 12 reports the failure stage, including a rejection code or unexpected byte count when available. No response can mean the MOST route cannot reach DSC. Engine telemetry continues independently of that result.

### First dial turn

Manager 0.43 can start without an absolute dial position. Its [decoder](https://github.com/NBTFoundry/manager/blob/v0.43.0/src/most/controller_feed.cpp#L95-L110) consumes the first position as a baseline. SupraPro cannot infer the missing direction. Vertical tilt changes layouts only on driving pages. It cannot recover a missing rotary step. A reliable fix needs Manager to obtain the previous physical position before the first turn. Run `./tools/test-controller.sh` after packaging to reproduce both launch paths with the pinned Manager and SDK sources.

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

Only one request runs at a time. At standard cadence the earliest next request is `max(sent + 50 ms, received + 20 ms)`. This keeps request starts at least 50 ms apart and reserves at least 20 ms after a reply. Earlier builds waited 50 ms after every response. Each channel still respects its own minimum interval. It asks for each signal once, then prioritises the largest fraction of lifetime used. The total response time of the last eleven completed exchanges sets a lower bound on the scheduling weights so a slow route still gets to the temperatures. The display always uses the original expiry limits. A failed read delays that channel for five seconds, except for a correctly framed AFR reply outside the accepted range. Since build 4, SupraPro keeps that channel on its normal schedule (250 ms minimum between requests). See [recovery](#recovery-checks-after-build-15) for transport failures. The table below describes the core channels.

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
