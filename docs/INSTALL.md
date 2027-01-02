# Install SupraPro with NBT Manager

**Already paired with the car?** [Skip to the signed package](#install-your-package).

SupraPro runs inside NBT Manager on NBT Evo iDrive 6 at 1280 × 480. The development baseline is Manager 0.43.0 and firmware NBTevo_T23235J. Other combinations are unverified. You can [try it on a Mac](../desktop/README.md) without changing your car.

> Modifying head-unit software can disable iDrive and require professional recovery. Read [NBTFoundry’s risk notice](https://github.com/NBTFoundry/manager/blob/main/DISCLAIMER.md) first. Park, ensure stable battery support and stop before starting an update if power or connectivity is unreliable.

## Get Manager

1. **Phone.** Follow [NBTFoundry’s beta instructions](https://nbtfoundry.github.io/beta.html) for [iPhone via TestFlight](https://testflight.apple.com/join/qFBAC9W4) or [Android via Google Play](https://play.google.com/store/apps/details?id=org.nbtfoundry.manager). Android users can also get the APK and checksum from [official releases](https://github.com/NBTFoundry/mobile-app/releases/latest).
2. **Car.** If **Media/Radio → NBT App Manager** already opens, keep that installation. Otherwise follow the [official installer guide](https://github.com/NBTFoundry/installer#readme). Download the [desktop installer for macOS, Windows or Linux](https://github.com/NBTFoundry/installer/releases/latest), keep internet available for the Manager download and connect using ENET. Confirm it identifies the supported head unit before following its install and restart prompts. The phone app also offers [Install NBT Manager on a car](https://github.com/NBTFoundry/mobile-app#readme) with a compatible adapter.
3. **Pair once.** In iDrive open NBT App Manager → Pair a phone → Wi-Fi. On the phone open **Car → Pair a car**, scan the displayed code and confirm matching digits on the car. Download or save the package before joining the car’s Wi-Fi if that connection interrupts internet access.

## Install your package

1. Visit [SupraPro Releases](https://github.com/levibuzolic/suprapro/releases). Read the release notes and expand **Assets**. If there are no published packages, use the Mac preview or [build and sign locally](SUPRAPRO.md#local-signing-and-updates).
2. Save **SupraPro-N.nbt** for engine data or **SupraPro-demo-N.nbt** for the optional simulation. For example, **SupraPro-17.nbt** appears as **SupraPro** version **build-17**. For a first install also save **SupraPro.pem**. Ignore GitHub’s source archives. There is no need to compile a published package or enable SSH.
3. Check the signer before adding trust. The release notes give the SHA-256 fingerprint of the public key in DER format. Manager shows its first 16 hex digits. The checksum of the PEM file in **SHA256SUMS** is different. If checking all three downloaded files on a Mac, run `shasum -a 256 -c SHA256SUMS` in their folder.

**SupraPro release signer** · Compare **`aff6 58b9 6119 bed8`** against both screens. Stop on any difference. The [public key](../release/SupraPro.pem) has DER SHA-256 `aff658b96119bed8250e907e66f3bfb73bd4a6daa01876f4997f5d8775be4c36`. Self-built packages have their own signer.

**Existing private builds** are bound to their original signing key. Adding another public key will not change that. Keep using your existing signer for updates unless you have planned a separate migration.

**Upgrading from builds 1–7?** The old **SupraPro Live** is now **SupraPro** (ID `suprapro-live`). The original simulation is **SupraPro Demo** (ID `suprapro`). Both use the same icon. Confirm the app ID or version before removing anything. You can install the engine dashboard on its own.

### Review in Manager

1. **First use of your key.** Open **Car → Developer keys** in the [phone app](https://github.com/NBTFoundry/mobile-app/blob/main/docs/ui.md). Import the public PEM, compare the phone and car fingerprints with the verified release fingerprint or your local signing output and approve only a match. Trust applies to other apps signed by that key too.
2. **Send the app.** Open **More → Downloads**, choose the local `.nbt` file and follow the install prompts. The phone sends the package. Review and approve it in iDrive.
3. **Check the review.** Confirm name, version, signer and requested access against the table. Cancel on any mismatch. Wait for Manager to confirm installation. Updates also run a health check.

| Application | Expected access |
| --- | --- |
| SupraPro Demo | Display, runner and controller. All readings simulated. |
| SupraPro | Display, controller, read-only car data for `driving.acceleratorPedal`, `engine.RPMSpeed`, `driving.speedActual`, `driving.acceleration`, `driving.brakeContact`, `driving.clutchPedal`, `driving.gear` and `vehicle.units` (build 20) and MOST receive/transmit on `06.F0.050` with control registration `06.F0`. Manager permits transmission on this function. The four tyre functions on `05.00` (`C1F`, `C01`, `C02`, `C09`) each request receive and transmit access with control registration `05.00`. The app limits these to empty Get requests at most once a second per function. SupraPro reads eleven core engine identifiers, nine additional identifiers on Cooling and Fuel and during idle time on a responsive Manager gateway and, only during the optional parked test, two read-only DSC queries for identity and pedal travel. Since build 19 SupraPro also requests Manager engine diagnostics (`12:read`) for engine routing. |

## Open and use

Open **Media/Radio → NBT App Manager**, highlight the app and briefly press the dial. Both apps launch here. Neither adds an entry under My Vehicle. Once installed, SupraPro runs on the head unit without a phone.

**For a direct launch** on Manager 0.43, highlight SupraPro, press **OPTION** and assign an unused **App shortcut**. The shortcut appears in Media/Radio and can be saved to a favourite button. Choose **Later** to keep testing without restarting iDrive. The assignment works immediately, but the displayed name changes only after applying it with a restart. See [Manager’s shortcut documentation](https://github.com/NBTFoundry/manager/blob/v0.43.0/plugin/README.md).

- Turn the dial to change pages. Manager 0.43 can consume the first turn after launch. Press **Back** to exit. If an app stays running, hold the dial on its Manager icon to stop it.
- **SupraPro Demo** shows a simulation label. Press to pause or resume.
- **SupraPro** needs other diagnostic dashboards closed. From Overview turn left for Drive, Fuel and Cooling. Press the dial from a dashboard to enter **Feeds**. Turn through Feeds, Signals, Session, Health and Tyres. Press on Session to reset timing statistics. Press on the others to return to your dashboard.
- With SupraPro stopped, press **OPTION** on its Manager entry to edit units, opening page and Overview panel. **Engine requests** defaults to Auto. Choose Single to compare individual reads. **Diagnostics** defaults to Standard. Extended adds Manual and Travel after Tyres. Only press on Travel while parked to start the [optional brake test](SUPRAPRO.md#brake-travel-test). Relaunch to apply settings.
- **Engine connection** defaults to **Manager** from build 20. Saved choices survive upgrades. Choose **Most** for direct MOST. **Fallback** starts there and can switch to Manager for the rest of the session. **Manager** uses the host from launch. The host chooses Ethernet or MOST. During Manager engine reads Travel is disabled. Auto and Single use individual requests. The experimental [Trial setting](SUPRAPRO.md#build-25-feed-reliability) is for controlled parked comparisons on Manager only. With Most or Fallback, Trial behaves like Auto and any handoff to Manager uses singles. Tyres stay on MOST. Relaunch to apply.
- **Health reports** defaults to Local. The last two recorded sessions stay in the app’s data folder. Choose Off to stop future saves. See [report contents and retention](HEALTH.md).
- **If the app is missing**, check the installed app list and the result of the health check. If the display stays blank or input stops working, stop testing. Use Manager’s recovery controls.

## Update or remove

Stop the app, then send a package with the same identity and signer and a higher sequence. Review it in iDrive again. SupraPro and SupraPro Demo update independently. Manager can roll back an update that fails its health check. Check the installed version before retrying. To uninstall, select only the relevant SupraPro app in the paired phone’s Apps list and confirm removal on the car. Removing a developer key is a separate action.
