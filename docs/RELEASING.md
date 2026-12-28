# Publishing SupraPro

For installation, see [Install with NBT Manager](INSTALL.md). This page is for maintainers.

## What a release includes

A single GitHub prerelease contains two independent NBT Manager packages for ARM NBT Evo, one public key and a checksum file. Both packages use the same build number. Choose an unused number of at least 24, greater than all earlier public or test builds intended to receive this update. Keep the same release signer across versions. Changing the key breaks in-place updates.

| File | Purpose |
| --- | --- |
| `SupraPro-demo-N.nbt` | SupraPro Demo, simulated drive |
| `SupraPro-N.nbt` | SupraPro, eleven core readings, nine extra engine identifiers on the detail pages and during idle time, eight read-only iDrive properties, four explicit tyre reads and optional parked DSC brake travel checks |
| `SupraPro.pem` | Public developer key for first-time setup |
| `SHA256SUMS` | SHA-256 of those three files |

Build 20 packages `SupraPro-20.nbt` as `build-20` under the existing `suprapro-live` ID and `SupraPro-demo-20.nbt` as `demo-20` under `suprapro`. Check that only the engine dashboard requests `car-data` for the eight properties in the [installation guide](INSTALL.md#install-your-package). Check for exactly `12:read` on the engine dashboard and no diagnostic grant on Demo. Verify that the Vehicle transmit grant names only C1F, C01, C02 and C09 on 05.00. The app enforces read-only operations on these functions.

## One-time setup

1. Create a GitHub Actions environment named `release`. Limit deployments to the **main branch only** and require a trusted maintainer to review deployments. Review changes to release scripts and workflows before approving. Regular builds and pull requests need no secrets.
2. Generate a dedicated RSA-3072 key outside the checkout. Do not use a personal test key. Keep a protected backup. Store the private PEM as the environment secret `SUPRAPRO_RELEASE_PEM` using standard input. Never paste it into workflow inputs, issues or command arguments.
3. Pin the public key fingerprint as the environment variable `SUPRAPRO_SIGNER_SHA256`. Use the full lowercase SHA-256 of the DER public key. Verify it independently and record it in the [installation guide](INSTALL.md) before publication.

```sh
# KEY is the full path to the dedicated private PEM on a trusted Mac.
openssl pkey -in "$KEY" -pubout -outform DER | shasum -a 256
gh secret set SUPRAPRO_RELEASE_PEM --env release < "$KEY"
gh variable set SUPRAPRO_SIGNER_SHA256 --env release --body "$FINGERPRINT"
```

## Build, review and publish

1. Open [Actions → SupraPro packages](https://github.com/levibuzolic/suprapro/actions/workflows/release.yml) and choose **Run workflow** on main. Enter the sequence and leave the draft option **off** for a rehearsal. The build runs host and gallery checks, builds both ARM payloads and tests replay. A fresh runner signs with a disposable key, verifies the packages and discards them. Only unsigned inputs pass between jobs.
2. Check the commit and results. Run again with the draft option **on**. Approve the release environment only after reviewing the exact source commit, permissions and build. A separate runner signs the staged payloads, checks the fingerprint, verifies both packages, then creates a **draft prerelease**. Only the signing step receives the key. Signed packages are attached directly to the draft.
3. Under [Releases](https://github.com/levibuzolic/suprapro/releases), download all four assets to an empty folder. Run `shasum -a 256 -c SHA256SUMS`. Confirm the signer matches the published fingerprint. Verify the target commit, package versions and bridge permissions. Add release notes, tested firmware, known issues and any unverified features.
4. Run the [parked checks](parked-test.md) on an authorised development unit with stable power. Check installation, settings, Back and relaunch. For subsequent builds, verify an upgrade with the same signer. Keep a working private installation intact when it uses another key.
5. Publish the reviewed prerelease manually. Confirm the four assets are available while signed out. A draft is visible only to collaborators with the appropriate access. Never distribute a disposable test package.

## Local rehearsal

From a clean checkout with the [build prerequisites](SUPRAPRO.md#build-on-apple-silicon), run the following commands. No signing credential is necessary. Staging refuses to overwrite an existing `build/stage/demo` or `build/stage/live` directory.

```sh
./tools/package-manager.sh --stage 24
./tools/package-manager.sh --stage --live 24
./tools/test-release.sh 24
```

## Optional NBTFoundry catalogue

GitHub downloads use a developer key. The [community submission process](https://github.com/NBTFoundry/community-apps#submit-an-application) is separate. NBTFoundry reviews a pinned source commit and SDK, builds it and signs accepted packages with its own key. Plan app identity and migration before submitting. Resolve SupraPro’s diagnostic lease and MOST access with maintainers against their [vehicle access rules](https://github.com/NBTFoundry/community-apps#talking-to-the-car). A self-signed GitHub release does not add a catalogue entry.
