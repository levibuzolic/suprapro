# Install SupraPro with NBT Manager

**Already paired with the car?** [Skip to the signed package](#install-your-package).

SupraPro runs inside NBT Manager on NBT Evo iDrive 6 at 1280 × 480. The development baseline is Manager 0.43.0 and firmware NBTevo_T23235J. Other combinations are unverified. There is no public SupraPro download yet. You can [try it on a Mac](../desktop/README.md) without changing your car.

> Modifying head-unit software can disable iDrive and require professional recovery. Read [NBTFoundry’s risk notice](https://github.com/NBTFoundry/manager/blob/main/DISCLAIMER.md) first. Park, ensure stable battery support and stop before starting an update if power or connectivity is unreliable.

## Get Manager

1. **Phone.** Follow [NBTFoundry’s beta instructions](https://nbtfoundry.github.io/beta.html) for [iPhone via TestFlight](https://testflight.apple.com/join/qFBAC9W4) or [Android via Google Play](https://play.google.com/store/apps/details?id=org.nbtfoundry.manager). Android users can also get the APK and checksum from [official releases](https://github.com/NBTFoundry/mobile-app/releases/latest).
2. **Car.** If **Media/Radio → NBT App Manager** already opens, keep that installation. Otherwise follow the [official installer guide](https://github.com/NBTFoundry/installer#readme). Download the [desktop installer for macOS, Windows or Linux](https://github.com/NBTFoundry/installer/releases/latest), keep internet available for the Manager download and connect using ENET. Confirm it identifies the supported head unit before following its install and restart prompts. The phone app also offers [Install NBT Manager on a car](https://github.com/NBTFoundry/mobile-app#readme) with a compatible adapter.
3. **Pair once.** In iDrive open NBT App Manager → Pair a phone → Wi-Fi. On the phone open **Car → Pair a car**, scan the displayed code and confirm matching digits on the car. Download or save the package before joining the car’s Wi-Fi if that connection interrupts internet access.

## Install your package

For now, [build and sign locally](SUPRAPRO.md#local-signing-and-updates). Transfer only the signed `.nbt` and public `SupraPro.pem` to your phone. Keep the private key on your development machine. No separate SupraPro installer, SSH session or change to an existing SupraLink installation is needed.

1. **First use of your key.** Open **Car → Developer keys** in the [phone app](https://github.com/NBTFoundry/mobile-app/blob/main/docs/ui.md). Import the public PEM, compare the phone and car fingerprints with your signing output and approve only a match. Trust applies to other apps signed by that key too.
2. **Send the app.** Open **More → Downloads**, choose the local `.nbt` file and follow the install prompts. The phone sends the package. Review and approve it in iDrive.
3. **Check the review.** Confirm name, version, signer and requested access against the table. Cancel on any mismatch. Wait for the health check to finish before launching.

| Application | Expected access |
| --- | --- |
| SupraPro · red SP | Display, runner and controller. All readings simulated. |
| SupraPro Live · blue LIVE | Display, controller and MOST receive/transmit on `06.F0.050` with control registration `06.F0`. Manager permits transmission on this function. SupraPro restricts itself to eleven read-only engine queries. |

## Open and use

Open **Media/Radio → NBT App Manager**, highlight the app and briefly press the dial. Both apps launch here. Neither adds an entry under My Vehicle.

- Turn to change pages. Press **Back** to exit. If an app stays running, hold the dial on its Manager icon to stop it.
- **Demo** shows a simulation label. Press to pause or resume.
- **Live** needs other diagnostic dashboards closed. Start with **Signals** to check freshness, then **Session** for missed readings. Press on Session to reset its counters. With Live stopped, press **OPTION** on its Manager entry to edit units and opening page. Relaunch to apply.
- **If the app is missing**, check the installed app list and the result of the health check. If the display stays blank or input stops working, stop testing. Use Manager’s recovery controls.

## Update or remove

Stop the app, then send a package with the same identity and signer and a higher sequence. Review it in iDrive again. Demo and Live update independently. Manager can roll back an update that fails its health check. Check the installed version before retrying. To uninstall, select only the relevant SupraPro app in the paired phone’s Apps list and confirm removal on the car. Removing a developer key is a separate action.
