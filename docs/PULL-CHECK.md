# Retrieve one parked check

After the [one-minute parked check](parked-test.md) shows **Report saved**, remember the **run number** and exit with Back. Retrieve it before starting a new check. With the vehicle safely parked, use the authorised wired connection to retrieve the saved check. This command reads one dedicated `suprapro-check.tsv`. It cannot start the check, enable access, search for a car, change vehicle files or retrieve other logs.

## Repeat a pull

From the project root with Python 3.10 or later and the existing approved OpenSSH login, run the following. Replace the example run number with the number on the car.

```sh
python3 -B tools/pull_check.py --config /private/path/check.json --expect-run 7
```

On Windows, use `py -3` in place of `python3` and your local paths. Omit `--expect-run` only when you plan to compare the run number manually. The original TSV alone is sufficient for later analysis.

## Prepare the private profile once

Store the following JSON in a local private file **outside the source checkout**. These are documentation placeholders. Supply verified details from your own provisioning records.

```json
{
  "host": "192.0.2.1",
  "user": "owner",
  "known_hosts": "/private/path/trusted-host",
  "data_dir": "/example/data/suprapro-live",
  "out": "/private/path/checks"
}
```

- Use the application processor’s verified IPv4 address and the absolute app data folder ending in `/data/suprapro-live`. The read checks for `hu-omap` before touching the file.
- The dedicated known-hosts file must contain exactly one already verified OpenSSH public host key line. Use the same literal IPv4 address, key type and base64 key, separated by spaces. No comments, aliases or wildcards. Never put passwords or private keys in either file. Resolve a key mismatch through your trusted provisioning records.
- Use absolute local paths for `known_hosts` and `out`. On Windows use forward slashes in JSON paths such as `C:/Private/checks`. Choose a private folder for each car. The parent folder must exist. The tool creates the last directory if missing. On macOS use owner-only permissions such as mode 600 for the profile and 700 for the output directory. Windows users must restrict access through their account permissions.
- The client uses noninteractive public-key login on the default port. It ignores custom SSH configuration, disables forwarding and requires the supplied host key. It uses a 30-second process timer, reads a regular non-link file and rejects reports larger than 64 KiB. No SFTP subsystem is needed.

## Analyse an existing file offline

```sh
python3 -B tools/pull_check.py --file /private/path/suprapro-check.tsv --out /private/path/checks --expect-run 7
```

This mode never invokes SSH. Both modes validate the dedicated check fields with the Health analyser and print the report. Each new snapshot has a private directory named by run, numeric result and full SHA-256. It contains the original TSV, `report.txt` and `report.json`. JSON retains the Health analysis including `check` and adds `archive` metadata. Keep these private. An identical pull leaves existing files intact.

| Exit | Meaning |
|---|---|
| 0 | Newly archived complete check. Read the coverage and follow-up guidance. Completion does not guarantee every sensor worked. |
| 1 | New snapshot still running, cancelled, interrupted, or stopped for motion or uncertain speed. |
| 2 | Configuration, connection, validation or storage failure. |
| 3 | Duplicate, earlier run, reused final run number or mismatch with the requested number. Verify the car display before relying on it. |

A checkpoint can precede the final file for the same run. Both are kept. The check result is separate from the launch-wide `ended` flag. A completed check can have `ended=0` while the dashboard is open. Run numbers can reset after app data loss. The first pull into a new folder has no prior baseline. Neither a recent download nor a changed digest proves the check just ran.

For synthetic tests use `python3 -B tests/simulators/test_pull_check.py`. The tests replace SSH with an offline process double. They do not validate a live connection, Windows permissions or vehicle firmware.
