# SupraPro recording pilot

**Status** · Live executable and host tests only. No car, firmware storage, physical USB or real SSH/SFTP transfer has been validated by these tests. Recording starts off each launch. Simulation and installation health checks must not record. No new vehicle subscriptions, diagnostic requests, network services or auto-starts are required.

## On the Live screen

1. Park safely. Push the controller and choose **Start recording**. The first use each launch asks for local recording consent and defaults to Cancel. Two distinct fresh zero vehicle-speed readings from the engine controller and no current iDrive motion veto are required for that prompt. These software checks alone cannot establish that the car is parked.
2. Wait for **REC** and the timer. **STARTING** means that local storage is being checked. Inputs during startup can be missed. **GAP** means at least one event did not fit. A marker uses **Actions → Mark event**. Move between screens without starting a second file. Resetting a display session or ending a stint does not stop recording.
3. Choose **Stop recording**. Wait for **SAVED** or **SAVED GAPS** and note the slot. Keep copies private. Files can contain speed, engine readings, acceleration, pedal and brake observations, wheel data and event markers. They omit wall time, GPS, VIN, raw diagnostic responses and network identities.
4. Stop and verify exports before uninstalling. No automatic deletion or overwrite. **STORAGE FULL** can mean occupied slots, local quota or the free-space reserve. A closed file can end at the quota. **INTERRUPTED** can leave a closed shorter file. Check its stop reason. **REC FAILED** or a leftover `.part` needs review. No partial file is accepted by the desktop importer.

Switching away ends the capture when an interruption becomes observable. A Manager pause can suspend every application thread without advance warning. Resume detection uses a latched SIGCONT signal, show notification or a gap over 500 ms. Each ends the current recording, with no automatic restart. During a hard suspension the user interface, disk sync and cleanup cannot run. The test covers the latch and resume path. Signal delivery order, exact focus ownership and recovery after power loss still require target verification. Keep the dashboard in front while recording and close it normally before importing.

## Local desktop operations

Use Python 3.10 or newer. Run these commands from the checkout root, substituting a trusted closed file and an existing private destination directory. On Windows use `py -3` in place of `python3`. Names are illustrative.

```sh
python3 -B native/manager/recordings.py inspect suprapro-1.spr
python3 -B native/manager/recordings.py import suprapro-1.spr private-folder
python3 -B native/manager/recordings.py csv suprapro-1.spr drive.csv
python3 -B native/manager/recordings.py usb suprapro-1.spr selected-folder
```

**Import** validates structure, size, complete packets, sequence losses, footer and CRC-32, then writes and verifies a local copy named by SHA-256. Existing files are refused. Identical contents share a digest even across drives. **CSV** writes one event per row and leaves unavailable values blank. **USB** is a computer-side copy to a folder the owner selects. It uses a new folder with exclusive DATA.spr and READY.TXT files, with no hard links or overwrite. It does not enumerate drives or write to the car's USB port. Use only trusted directories without concurrent writers. If a write, sync or read-back fails, treat the entire destination as unconfirmed. A marker file alone cannot prove durability. Reopen DATA.spr with **inspect** and compare its full digest against the original before relying on it. Keep the source.

## Optional authorised one-slot pull

Only after confirming the head unit, processor, app identity, data directory and existing authorised key-based login. Exit the dashboard first. The command never enables access, searches the network or tries other files or hosts. Supply the independently verified address and app folder. The example uses a documentation-only address and an illustrative folder. Do not use those values on a vehicle.

```sh
python3 -B native/manager/recordings.py pull private-folder --transport ssh --host 192.0.2.1 --user owner --known-hosts trusted-host --data-dir /example/data/suprapro-live --slot 1
```

- Provide one trusted OpenSSH known-hosts line in a private file with exactly three fields, the literal IPv4 address, key type and base64 public key. No wildcard, comments or hashed aliases. Use a key independently verified during provisioning. Never copy a private key into this file. No prompts to trust a new or changed host.
- **ssh** uses the installed OpenSSH client on the default port, noninteractive public-key authentication, a dedicated strict host pin and no forwarding. Existing custom SSH configuration is ignored. Only the fixed selected regular file is read. The remote environment must support file tests and binary-safe `cat`. Unexpected output or incompatible firmware fails the import. The client process has a 60-second kill timer. See the [OpenSSH client](https://man.openbsd.org/ssh) and [host verification options](https://man.openbsd.org/ssh_config).
- **sftp** requires a separately installed current Paramiko 3.1+ on the computer, a configured local SSH agent and an already supported subsystem. Select it explicitly with `--transport sftp`. It uses only the supplied host key, refuses missing keys and checks type and size before reading. Individual timeouts do not set a whole-session deadline. See [Paramiko SSHClient](https://docs.paramiko.org/en/stable/api/client.html) and [SFTP](https://docs.paramiko.org/en/stable/api/sftp.html).
- Both transports accept only a simple absolute data path ending in `/data/suprapro-live` and a slot number 1–8. No remote shell input, deletion, listing or automatic fallback is offered. The host pin authenticates the SSH endpoint. It cannot establish which processor or build is running by itself. The digest is computed locally and verifies copy identity. It is not a signature from the vehicle.

## Storage and format

One foreground writer uses the host-provided private `NBT_DATA_DIR` (last component must be an owned directory with mode 0700). Runtime assumes Manager's single app owner and a trusted, stable directory. An exclusive `suprapro-N.part` is synced, closed and renamed to `suprapro-N.spr` only on orderly completion with rows. Eight slots and 16 MiB total include unfinished files. Writes require at least 128 MiB plus a 64 KiB margin free. The writer stages at most 128 rows and drains on a one-second tick or at capacity, with a five-second sync target. Actual timing depends on scheduling and storage. Neither rename nor immediate read-back proves durability. A blocked system call can delay teardown. There is no automatic recovery, multipart rotation, on-car USB write, server, rolling deletion, compression or background capture.

The queue holds 1,024 rows (32 KiB) shared by both producers. A mutex protects short state and queue operations. No read, file write or sync occurs under that mutex. Whole packets are refused on overflow. The recorder preserves per-attempt sequence gaps and final losses. Each queued row occupies 32 bytes, plus 48 bytes per file. At 118 rows/s a completely empty 16 MiB allowance lasts about 74 minutes. At 320 rows/s it lasts about 27 minutes. Neither is a promised duration.

SPR1 has a 16-byte header, fixed-width rows and a 32-byte footer. All integers and IEEE binary64 values are little-endian. The exact wire dictionary is in `recordings.py`. The older synthetic SPL1 experiment is a different format and is not imported.

| Field | Meaning |
|---|---|
| Header | SPR1, version 1, row width 32, ten zero bytes |
| Row | u32 start ms, u32 observed ms, u32 attempted row number, u32 packet number, binary64 value, then one byte each for signal, source, flags, transport outcome, decoder issue and negative response code (255 absent), two reserved zero bytes |
| Flags | Bits 0–3 indicate valid, background probe, engine group and CDS selected for the dashboard. Higher bits are reserved |
| Footer | END1, u32 row count, lost rows, duration ms, markers, reason (0 stopped, 1 interrupted, 2 quota), reserved zero and CRC-32 over all preceding bytes |

Times are monotonic elapsed milliseconds since Start. Engine start is conservative scheduler time and observed is local completion after the read. CDS uses the original local feed timestamp, including a speed update read by the controller just before the next frame. Tyre start comes from report age and observed marks the frame that first saw the counter advance. Neither physical sensor time nor first visible paint is measured. Packets from different producers can arrive in different timestamp order. Repeated rendering is never a second measurement.

Only fresh advancing valid CDS observations after the initial baseline are logged. Invalid or overwritten callbacks and single-axis-only motion can be missed. Tyres record the latest new pressure or temperature reports with per-corner validity, subject to status and unit checks. Gaps count queue losses, not missing source updates. Brake values are raw contact codes. Speed is km/h, temperatures °C, pressures PSI and acceleration g. Distinguish a failed grouped request from three valid members. A valid pump speed can have a missing current. Keep the original SPR1 as the authoritative file.

## Offline checks

With the prepared Manager SDK, glyphs and a C++11 host compiler, run `python3 -B native/manager/test_recording.py`. The suite builds the C++ fixture in a temporary folder, verifies the resulting binary and CSV, simulates interrupted local copies, and mocks both network adapters. The separate `test_recording_live.cpp` uses an in-process SDK socketpair with synthetic zero speed, consent, a marker and a latched interruption. It needs the same SDK sources as `test_live.cpp`. Real target checks must cover free space, sync and shutdown latency, permissions, menu behavior, interruption ordering, playback and authorised transfer on both desktop platforms.
