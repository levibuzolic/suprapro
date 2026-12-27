# Manager rendering benchmark

Run from the checkout root after a [Manager build](SUPRAPRO.md#build-on-apple-silicon) has prepared the SDK headers and glyph atlas.

```sh
./tools/benchmark-manager.sh
```

The benchmark runs offline. It needs a C++11 compiler and the existing `build/manager/glyphs.inc` and `build/manager/sdk/include`. To reuse those inputs in another worktree, set `MANAGER_INPUTS` to the matching build directory. The binary stays in the current checkout’s `build/manager`. No dashboard files change.

```sh
MANAGER_INPUTS=../suprapro/build/manager ./tools/benchmark-manager.sh
build/manager/benchmark > build/manager/repeat.csv
```

The CSV reports elapsed milliseconds per 1280 × 480 frame. Each page gets 20 warm-up frames and 200 timed frames. The pages alternate at each synthetic timestamp, advancing by 50 ms per round without sleeping. The p50 and p95 columns use nearest-rank percentiles. The grid hash samples the rendered pixels after each measurement. Compare hashes between runs with identical inputs on the same machine to check that the workload is stable. This sparse sample complements the full gallery checks.

- **SupraPro Demo** (`demo`) measures the normal `Demo::draw` path, including generation of the simulated drive, histories and the simulation label.
- **SupraPro** (`live`) measures `drawLive` for all eight dashboards and three diagnostics pages using an in-memory synthetic view. One of the eleven channels updates each round in rotation, with a synthetic 25 ms response delay. Preparing that view is outside the timed region. This measures drawing cost only. It does not exercise the MOST scheduler or the iDrive feeds. Trail and Trace histories are empty in this benchmark.

Compare repeated runs on the same host with similar CPU load and power settings. These numbers exclude window presentation, graphics uploads, transport, scheduling and frame pacing. They cannot establish head-unit performance.
