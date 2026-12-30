#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>

#include "trine/cluster.hpp"
#include "trine/network.hpp"
#include "trine/protocol.hpp"

namespace trine {

// One crash to test. Everything about it follows from the seed.
struct Scenario {
    std::uint64_t seed;
    Tick crash_at;
    Tick write_interval;
    LinkQuality link;

    [[nodiscard]] static Scenario from_seed(std::uint64_t seed);
};

struct Outcome {
    Index saved;      // What the client was told is safe.
    Index recovered;  // How much of that the new primary really has.
    std::size_t promoted;
    bool at_risk;  // At least one backup was missing a saved entry.

    [[nodiscard]] Index lost() const noexcept { return saved - recovered; }
};

struct Event {
    enum class Kind { Write, Drop, Store, Saved, Crash, Promote };

    Tick at;
    Kind kind;
    std::size_t backup;  // Meaningful for Drop, Store and Promote.
    Index index;
};

using Observer = std::function<void(const Event&)>;

// Runs the cluster until the primary dies, promotes a backup, and checks every
// entry the client was told is saved against the new primary's log.
[[nodiscard]] Outcome simulate(const Scenario& scenario, const Protocol& protocol,
                               const Observer& observer = {});

}  // namespace trine
