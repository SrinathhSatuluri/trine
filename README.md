# Trine

[![ci](https://github.com/SrinathhSatuluri/trine/actions/workflows/ci.yml/badge.svg)](https://github.com/SrinathhSatuluri/trine/actions/workflows/ci.yml) ![C++20](https://img.shields.io/badge/C%2B%2B-20-blue)

Trine is a replicated log and a deterministic crash simulator, written from scratch in C++20. It kills the primary server thousands of times and checks that everything reported as saved is still there.

**[Architecture](https://srinathhsatuluri.github.io/trine/architecture.html)** · **[Crash explorer](https://srinathhsatuluri.github.io/trine/)**

## The problem

An app says your work is saved. A second later, the server holding it dies and a backup takes over. Is your work still there?

That depends on two decisions:

1. **When to say "saved".** As soon as the primary has the entry, or once a backup has it too?
2. **Who takes over.** Any backup, or the one with the longest log?

Trine is a crash test for those decisions. It shows which rules keep the promise and how often the others break it, and it replays any failure step by step.

## How it works

<p align="center">
  <a href="https://srinathhsatuluri.github.io/trine/architecture.html"><img src="docs/images/architecture.gif" alt="The primary sends entries across an unreliable network to two backups. It dies, the shorter backup takes over, and an entry reported as saved is missing." width="900"></a>
</p>

The primary sends every entry to two backups over a network that drops, delays and reorders messages, and resends whatever is not confirmed. Then it dies. One backup is promoted, and its log is checked against everything the client was told is saved.

| Component | Role |
|---|---|
| [`log`](include/trine/log.hpp) | Append only sequence that refuses gaps and duplicates |
| [`network`](include/trine/network.hpp) | Seeded drops, delays and reordering |
| [`cluster`](include/trine/cluster.hpp) | Primary, backups and the promotion rule |
| [`simulation`](include/trine/simulation.hpp) | Runs one crash and checks what survived |

One seed fixes the network, the timing and the crash, so any failure can be replayed exactly.

## Demo

<p align="center">
  <a href="https://srinathhsatuluri.github.io/trine/"><img src="docs/images/demo.gif" alt="400 simulated crashes under three protocols, with one crash replayed step by step" width="900"></a>
</p>

Each dot is one of 400 real runs, placed by network delay, message loss and write rate. Solid red dots lost saved data.

## Results

10,000 crashes per protocol:

| Protocol | Saved when | Who takes over | Lost saved data |
|---|---|---|---:|
| `primary` | the primary has it | either backup | 45.0% |
| `quorum` | two of three servers have it | either backup | 8.0% |
| `quorum+longest` | two of three servers have it | the longest log | **0%** |

Not every crash is dangerous. Under both quorum rules, 1,655 of the 10,000 left at least one backup without a saved entry. Those are the crashes that put the promotion rule to the test: `quorum` lost data in 798 of them, `quorum+longest` in none.

**A second copy is not enough. The right copy has to take over.**

Logs have no gaps, so the longest one contains everything the other does. If a saved entry is on either backup, it is on the longest.

## Quick start

Needs CMake 3.20 and a C++20 compiler. The engine has no other dependencies.

```sh
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure

./build/bin/trine compare      # crash every protocol 10,000 times
./build/bin/trine replay 29    # step through a crash that breaks quorum
```

The tests require zero losses from `quorum+longest` over 20,000 seeds. They also require the two weaker protocols to fail, so a simulator that stops catching bugs fails too, and they check that enough of the crashes were dangerous.

## Project layout

| Path | Contents |
|---|---|
| `include/trine`, `src` | Engine |
| `apps` | Command line tool and web data exporter |
| `tests` | One test program per component |
| `web` | Source of the 3D architecture, built with [Three.js](https://threejs.org) |
| `docs` | Web pages and images |
| `scripts` | [Crash plot](docs/images/crashes.png) |

<details>
<summary>Rebuild the web pages and plot</summary>

```sh
./build/bin/export_viewer docs/data.js       # takes a few minutes
(cd web && npm ci && npm run build)          # writes docs/architecture.js

./build/bin/trine compare --runs 400 --csv runs.csv
python scripts/plot.py runs.csv docs/images/crashes.png
```

</details>

## Scope

Three servers, one primary failure per run, logs held in memory. There is no disk, no network partition and no second failover, so this is not a full consensus protocol like Raft.
