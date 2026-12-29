#include "trine/network.hpp"

#include <vector>

#include "check.hpp"

using namespace trine;

namespace {

// Sends 200 numbered acks and returns them in the order they arrive.
std::vector<Index> deliveries(std::uint64_t seed, LinkQuality quality) {
    Network network(quality, Random(seed));
    for (Index i = 1; i <= 200; ++i) network.send(0, Ack{0, i});
    std::vector<Index> order;
    for (Tick now = 0; now <= quality.max_delay; ++now) {
        while (const auto message = network.receive(now)) {
            order.push_back(std::get<Ack>(*message).last_index);
        }
    }
    return order;
}

void nothing_arrives_early() {
    Network network({0.0, 1}, Random(1));
    CHECK(network.send(5, Ack{0, 1}));
    CHECK(!network.receive(5));
    CHECK(network.receive(6));
    CHECK(!network.receive(6));
}

void drop_rate_is_respected() {
    CHECK(deliveries(1, {0.0, 10}).size() == 200);
    CHECK(deliveries(1, {1.0, 10}).empty());
    const auto half = deliveries(1, {0.5, 10}).size();
    CHECK(half > 60 && half < 140);
}

void same_seed_same_behavior() {
    CHECK(deliveries(7, {0.3, 10}) == deliveries(7, {0.3, 10}));
    CHECK(deliveries(7, {0.3, 10}) != deliveries(8, {0.3, 10}));
}

}  // namespace

int main() {
    nothing_arrives_early();
    drop_rate_is_respected();
    same_seed_same_behavior();
}
