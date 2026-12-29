#include "trine/network.hpp"

#include <utility>

namespace trine {

bool Network::send(Tick now, Message message) {
    const bool dropped = random_.unit() < quality_.drop_rate;
    const Tick delay = random_.between(1, quality_.max_delay);
    if (dropped) return false;
    in_flight_.emplace(Slot{now + delay, sent_++}, std::move(message));
    return true;
}

std::optional<Message> Network::receive(Tick now) {
    const auto next = in_flight_.begin();
    if (next == in_flight_.end() || next->first.first > now) return std::nullopt;
    return std::move(in_flight_.extract(next).mapped());
}

}  // namespace trine
