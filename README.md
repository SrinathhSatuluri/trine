<p align="center">
  <img src="docs/demo.gif" alt="400 simulated crashes under three protocols, with one crash replayed step by step" width="900">
</p>

---

[![ci](https://github.com/SrinathhSatuluri/trine/actions/workflows/ci.yml/badge.svg)](https://github.com/SrinathhSatuluri/trine/actions/workflows/ci.yml) ![C++20](https://img.shields.io/badge/C%2B%2B-20-blue)

Trine is a replicated message log written from scratch in C++20. A primary copies every write to two backups. A deterministic simulator then kills the primary thousands of times and checks that everything reported as saved is still there.

## Highlights

- Replicated log: one primary, two backups, resends for lost messages.
- Three protocols built from two separate rules: when to ack, and who takes over.
- Deterministic crash simulator: one seed fixes the network, the timing and the failure.
- Replay: any failing seed can be stepped through event by event.
- Interactive viewer: 400 real runs in a cube you can rotate and click.
- No dependencies beyond the standard library.
- CI on Linux and Windows, plus address and undefined behavior sanitizers.

## Architecture

<p align="center">
  <img src="docs/architecture.svg" alt="Architecture: primary, simulated network, two backups and a check after failover" width="900">
</p>

| Component | Role |
|---|---|
| [`log`](include/trine/log.hpp) | Append only sequence that refuses gaps and duplicates |
| [`network`](include/trine/network.hpp) | Seeded drops, delays and reordering |
| [`cluster`](include/trine/cluster.hpp) | Primary, backups and the promotion rule |
| [`simulation`](include/trine/simulation.hpp) | Runs one crash and checks what survived |

## Results

10,000 crashes per protocol, seeds 1 to 10,000:

| Protocol | Reports "saved" when | Who takes over | Crashes that lost data |
|---|---|---|---:|
| `primary` | the primary has it | either backup | 4,500 |
| `quorum` | two of three servers have it | either backup | 798 |
| `quorum+longest` | two of three servers have it | the backup with the longest log | **0** |

Two copies are not enough if the wrong backup takes over.

![The same 400 crashes under each protocol](docs/crashes.png)

## Quick Start

```sh
cmake -S . -B build
cmake --build build --config Release

./build/bin/trine compare      # crash every protocol 10,000 times
./build/bin/trine replay 29    # step through the first crash that breaks quorum
```

To explore the runs, open `viewer/index.html` in a browser.

## Tests

Needs CMake 3.20 and a C++20 compiler.

```sh
ctest --test-dir build -C Release --output-on-failure
```

The suite requires zero losses from `quorum+longest` over 20,000 seeds. It also requires the two weaker protocols to fail, which proves the simulator can catch a real bug.

<details>
<summary>Regenerate the figures</summary>

```sh
./build/bin/export_viewer viewer/data.js     # takes a few minutes
./build/bin/trine compare --runs 400 --csv runs.csv
python scripts/plot.py runs.csv docs/crashes.png
```

</details>

## Scope

Three servers, one primary failure per run, logs held in memory. There is no disk, no network partition and no second failover, so this is not a full consensus protocol like Raft.
