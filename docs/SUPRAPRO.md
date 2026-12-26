# SupraPro on NBT Manager

**Default build · local display demo.** The ARM module builds for NBT Manager's runner. It runs a synthetic drive with three Sport pages and five Lab pages. The lower right always says **SIMULATED** or **DEMO PAUSED**. The module requests only the display, runner and controller. It has no telemetry, network, diagnostic or file bridge grants. The [separate live experiment](#live-overview-experiment) builds locally as an unsigned executable.

[Software-rendered gallery](gallery/manager/README.md) · [Interactive Mac preview](../desktop/README.md) · [Layout studies](dashboard-design.md)

## Why this can be separate

| | SupraPro | Upstream SupraLink |
| --- | --- | --- |
| Installer | NBT Manager developer package, `.nbt` | NBTApps, `.nbtpkg`, or upstream Windows installer |
| Identity | `suprapro`, compatibility family `suprapro-evo-1` | `com.github.kchan438.supralink`, plugin `SupraLink`, connector 130 |
| Launch | Managed app inside App Manager | My Vehicle → SupraLink |
| Renderer | Shared [Sport](../native/sport/frame.h) and [Lab](../native/sport/lab.h) code | Original RHMI / fullscreen plugin |
| Data | Simulated only | Original collector and vehicle services |

The upstream [package manifest](../nbtapps/manifest.json) targets the same six files as stock SupraLink. Its [plugin](../native/plugin/SupraLink.manifest) and [runtime paths](../native/supralink/app_identity.h) also share that identity. Renaming a ZIP would leave those collisions. SupraPro uses the [managed app bridge](https://github.com/NBTFoundry/manager/blob/v0.43.0/docs/app-bridge.md) instead. It has no iDrive plugin, collector or new connector to register. Coexistence is a design goal pending a parked check.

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
# Example for a subsequent local build. Use an unused, increasing sequence.
./tools/package-manager.sh 2
```

The command rebuilds, checks the gallery, runs the [0.43.0 packager](https://github.com/NBTFoundry/manager/blob/v0.43.0/tools/package.py), and verifies the signature, manifest, digests, exact executable and presentation assets. It prints the package SHA-256 and the first 16 hex digits of the public key fingerprint. Only `SupraPro.pem` (public) and `SupraPro-demo-<sequence>.nbt` belong in `build/manager/transfer-<sequence>/`. A rebuild can produce a new digest because each package has a fresh package ID.

### Check a package without signing

```sh
./tools/package-manager.sh --check 3
./tools/package-manager.sh --check --live 1
```

Both checks run the host tests, compare the gallery and build the ARM payload. The pinned packager assembles the assets and manifest in a temporary directory. The check examines the signature request and stops before signing. No developer key is needed and no transfer folder is created. Use `python3 -B native/manager/test_package.py` for just the identity, permission and inventory tests.

The red **SP** icon identifies the simulated app. The blue **LIVE** icon identifies the independent telemetry app. After separate authorisation, `./tools/package-manager.sh --live 1` signs the first Live build using the local developer key and verifies the signed package. It writes `build/manager/transfer-live-1/SupraPro-live-1.nbt` and the public PEM. Live has its own increasing sequence, independent of demo builds. Check the exact app name and permissions before any transfer. The packaging command has no vehicle access.

## Handoff for a separately authorised parked session

Use the companion Supra project for the vehicle record. Check its `AGENTS.md`, `installed.md`, `catalog.md` and `notes.md` first. The intended baseline is NBT Evo T23235J, 1280 × 480, Manager 0.43.0 and a working NBTApps SupraLink beta.9. Record the actual firmware, Manager and phone versions, package digest, display results and recovery outcome privately. No connection, signing-key enrolment or installation is performed by the build scripts.

1. **Before changing anything** confirm a parked, powered session, a paired NBT Manager phone with developer-key support, and working App Manager input and exit. Keep the original SupraLink package and preferences intact. Stop if the installed versions, supported bridge or recovery options differ from the plan.
2. **Review trust separately.** On the paired phone choose the [public PEM](https://github.com/NBTFoundry/mobile-app/blob/main/src/protocol/developerKey.ts) as a developer key. Compare the phone and car fingerprints against the local signing output before approving. Never transfer the private key. Stop on any mismatch.
3. **Review the application.** Select the local `.nbt` in NBT Manager. Expect a SupraPro install or update, a matching digest and signer, and only `show,runner,controller`. Cancel on unexpected permissions, an update to another app, or any request to replace SupraLink. Wait for Manager’s health check. It exercises offscreen rendering and heartbeats without taking display or controller input.
4. **Check the display while parked.** Open Media/Radio → NBT App Manager and briefly press the dial on SupraPro. It has no separate My Vehicle entry. Verify the simulated label on all eight pages, full-panel edges, readable digits and animated inputs. Turn to change pages, press briefly to pause or resume and press Back to exit. Long push is Manager's stop control. The module targets 20 Hz. Check actual frame pacing on hardware. Stop on blank output, lost control, input leaking into iDrive or a restart.
5. **Recovery.** Exit and remove only SupraPro through NBT Manager if it misbehaves. Check normal iDrive navigation, stock SupraLink, BoostDeck and CarPlay separately. Review developer-key removal independently. Avoid replacing any existing plugin or changing the trust policy to force a failed installation.

## Live overview experiment

```sh
./tools/build-manager.sh --live --check-gallery
```

This builds **SupraPro Live** at `build/manager/suprapro-live`, an unsigned ARM QNX executable with Overview and Signals pages. Turn the dial to switch pages and press Back to exit. It runs the host tests with the real SDK diagnostics client and synthetic replies over a local Unix socket pair. [All four fixture frames](gallery/manager/README.md#live-overview-fixtures) carry a host-only simulation label. The build does no signing, installation or vehicle I/O. The default packaging command still targets only the demo.

The SDK’s [runner cannot use diagnostics](https://github.com/NBTFoundry/sdk/blob/1f5d80e9dbb338fc4f04b935178fa97714adef05/docs/native-apps.md). The [live descriptor](../native/manager/live.args) therefore uses its own identity `suprapro-live`, bridge 1.8, `show,controller,diag` and `12:read`. The [Manager bridge](https://github.com/NBTFoundry/manager/blob/v0.43.0/docs/diag-bridge.md) owns gateway selection, MOST fallback and tester leases. Only user mode starts a worker after video and readiness succeed. Health checks draw offline and send heartbeats. Back and Manager shutdown cancel pending reads.

The worker uses [SupraLink’s scalar definitions and decoders](../native/supralink/dashboard.h) without starting its independent collector or attaching to its private pipes. It issues only single-identifier service `0x22` reads to DME `0x12`. The class grant permits more services than the app uses. Each reply must have the correct positive service, identifier, exact payload width and a valid decoded value. A missing, rejected or expired channel shows a dash. The live app has no simulation fallback. It omits tyres, brakes, G forces and other sources outside this grant.

Turn to **Signals** to check which channels are fresh. Age starts at the request, including the wait for the reply. Expired readings have passed their limit. Invalid readings failed validation. A dash on Signals means there is no sample to age. The last request label gives the route and response time reported for that request alone. No extra requests are made for this screen.

Only one request runs at a time. The worker waits at least 50 ms after each reply and respects SupraLink’s minimum intervals. It asks for each signal once, then prioritises the largest fraction of lifetime used. The total response time of the last eleven completed exchanges sets a lower bound on the scheduling weights so a slow route still gets to the temperatures. The display always uses the original expiry limits. A failed read delays that channel for five seconds. A transport error delays all reads by at least two seconds. A missing channel or permission refusal stops polling.

| Maximum age | Signals |
| --- | --- |
| 1 second | Boost, RPM, accelerator, air–fuel ratio |
| 2 seconds | Speed, oil pressure |
| 5 seconds | Engine oil, coolant, gearbox, intake and outside temperatures |

The 30-second marker uses only observed boost samples and hides when boost expires. The original boost decoder subtracts a fixed 1.013 bar reference. Treat all values and warnings as unverified on this firmware. A separately authorised parked test would need to check gateway contention with other diagnostic dashboards closed, signal availability, scale, latency, shutdown and recovery. Keep vehicle observations in the companion project.


### Offline timing checks

The live test replays two minutes per fixed reply delay, sampling the screen state every 50 ms after a 10-second warm-up. The table compares the original round-robin order (8ece5e0) with the current scheduler. Each count is the number of frames with fresh boost. These are synthetic timings, independent of the car and host CPU speed.

| Reply time | Original | Current | Longest current gap between boost requests |
| --- | --- | --- | --- |
| 50 ms | 2095 / 2199 | 2199 / 2199 | 600 ms |
| 75 ms | 1590 / 2199 | 2199 / 2199 | 750 ms |
| 100 ms | 1324 / 2199 | 2145 / 2199 | 1050 ms |
| 300 ms | 427 / 2200 | 510 / 2200 | 3500 ms |

A slow route can still miss peaks and leave gaps. During the parked test, check the route and how often readings expire before drawing conclusions from a peak. Verify that Back returns control to Manager and that the other installed dashboards still open separately.
