<p align="center">
  <a href="https://srinathhsatuluri.github.io/trine/"><img src="docs/images/demo.gif" alt="400 simulated crashes under three protocols, with one crash replayed step by step" width="900"></a>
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
- Interactive 3D architecture that plays back real crashes.
- The engine needs nothing beyond the standard library.
- CI on Linux and Windows, plus address and undefined behavior sanitizers.

## Architecture

<p align="center">
  <a href="https://srinathhsatuluri.github.io/trine/architecture.html"><img src="docs/images/architecture.gif" alt="The primary sends entries across an unreliable network to two backups. It dies, the shorter backup takes over, and an entry the client was told is saved is missing." width="900"></a>
</p>

**[Open the interactive version](https://srinathhsatuluri.github.io/trine/architecture.html)** to step through a crash, switch protocols and rotate the scene.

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

![The same 400 crashes under each protocol](docs/images/crashes.png)

## Quick Start

```sh
cmake -S . -B build
cmake --build build --config Release

./build/bin/trine compare      # crash every protocol 10,000 times
./build/bin/trine replay 29    # step through the first crash that breaks quorum
```

The [crash explorer](https://srinathhsatuluri.github.io/trine/) and the [architecture](https://srinathhsatuluri.github.io/trine/architecture.html) run in the browser. Both also open straight from disk: `docs/index.html` and `docs/architecture.html`.

## Layout

| Path | Contents |
|---|---|
| `include/trine`, `src` | The engine |
| `apps` | `trine`, the command line tool, and `export_viewer`, which writes the data for the web pages |
| `tests` | One test program per component |
| `docs` | The web pages, ready to serve, and the README images |
| `web` | Source of the 3D architecture scene, built with [Three.js](https://threejs.org) |
| `scripts` | The crash plot |

## Tests

Needs CMake 3.20 and a C++20 compiler.

```sh
ctest --test-dir build -C Release --output-on-failure
```

The suite requires zero losses from `quorum+longest` over 20,000 seeds. It also requires the two weaker protocols to fail, which proves the simulator can catch a real bug.

<details>
<summary>Regenerate the figures and web pages</summary>

```sh
./build/bin/export_viewer docs/data.js     # takes a few minutes
./build/bin/trine compare --runs 400 --csv runs.csv
python scripts/plot.py runs.csv docs/images/crashes.png
cd web && npm ci && npm run build            # rebuilds docs/architecture.js
```

</details>

## Scope

Three servers, one primary failure per run, logs held in memory. There is no disk, no network partition and no second failover, so this is not a full consensus protocol like Raft.
