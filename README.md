# trine

A replicated message log in C++20, and a simulator that kills its primary server to find out whether saved data survives.

![400 crashes under three protocols](docs/crashes.png)

Each dot is one crash. Red means the client was told its data was saved, and it was gone after failover. All three panels replay the same 400 crashes. Only the rules change.

## Results

10,000 crashes per protocol, seeds 1 to 10,000:

| Protocol | Reports "saved" when | Who takes over | Crashes that lost data |
|---|---|---|---:|
| `primary` | the primary has it | any backup | 4,500 |
| `quorum` | two of three servers have it | any backup | 798 |
| `quorum+longest` | two of three servers have it | the backup with the longest log | **0** |

Two copies are not enough if the wrong backup takes over.

## Run it

Needs CMake 3.20 and a C++20 compiler.

```sh
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release

./build/bin/trine compare
./build/bin/trine replay 29
```

`compare` crashes every protocol and counts the losses. `replay` shows one crash step by step. Seed 29 is the first one that breaks `quorum`.

To redraw the figure (needs matplotlib):

```sh
./build/bin/trine compare --runs 400 --csv runs.csv
python scripts/plot.py runs.csv docs/crashes.png
```

## How it works

One primary takes writes and copies them to two backups over a simulated network that drops, delays and reorders messages. The primary dies at a random moment, a backup takes over, and every entry reported as saved is checked against the new primary's log.

Time, network and failures all come from one seed, so any failure can be replayed exactly.

| File | Role |
|---|---|
| `log` | append only sequence with no gaps |
| `network` | seeded message drops, delays and reordering |
| `cluster` | primary, backups, and the promotion rule |
| `simulation` | runs one crash and checks what survived |

## Scope

Three servers, one primary failure per run, logs held in memory. There is no disk, no network partition and no second failover, so this is not a full consensus protocol like Raft.

Inspired by FoundationDB's simulation testing and [Entropy](https://github.com/shreechaturvedi/entropy).
