#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

#include "trine/log.hpp"
#include "trine/random.hpp"

namespace trine {

// Simulated time. Nothing in the engine reads a real clock.
using Tick = std::int64_t;

struct Append {
    std::size_t backup;
    std::vector<Entry> entries;
};

struct Ack {
    std::size_t backup;
    Index last_index;
};

using Message = std::variant<Append, Ack>;

struct LinkQuality {
    double drop_rate;
    Tick max_delay;
};

// Drops, delays and reorders messages. The same seed always does it the same way.
class Network {
public:
    Network(LinkQuality quality, Random random) : quality_(quality), random_(random) {}

    // Returns false if the message was dropped.
    bool send(Tick now, Message message);

    // The next message due at or before `now`, if there is one.
    std::optional<Message> receive(Tick now);

private:
    // Due time first, then send order, so ties are always broken the same way.
    using Slot = std::pair<Tick, std::uint64_t>;

    LinkQuality quality_;
    Random random_;
    std::uint64_t sent_ = 0;
    std::map<Slot, Message> in_flight_;
};

}  // namespace trine
