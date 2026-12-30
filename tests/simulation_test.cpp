#include "trine/simulation.hpp"

#include <utility>
#include <vector>

#include "check.hpp"

using namespace trine;

namespace {

constexpr std::uint64_t kSeeds = 20'000;
constexpr const Protocol& kPrimary = kProtocols[0];
constexpr const Protocol& kQuorum = kProtocols[1];
constexpr const Protocol& kQuorumLongest = kProtocols[2];

std::uint64_t crashes_that_lose_data(const Protocol& protocol) {
    std::uint64_t failures = 0;
    for (std::uint64_t seed = 1; seed <= kSeeds; ++seed) {
        failures += simulate(Scenario::from_seed(seed), protocol).lost() > 0;
    }
    return failures;
}

// The promise: a saved entry survives the loss of the primary.
void quorum_with_longest_log_never_loses_data() {
    CHECK(crashes_that_lose_data(kQuorumLongest) == 0);
}

// If the weaker protocols passed too, the test above would prove nothing.
void simulator_catches_the_weaker_protocols() {
    const auto primary = crashes_that_lose_data(kPrimary);
    const auto quorum = crashes_that_lose_data(kQuorum);
    CHECK(quorum > 0);
    CHECK(primary > quorum);
}

// A crash only tests the promise if some backup was missing a saved entry.
void safe_protocol_survives_real_danger() {
    std::uint64_t at_risk = 0;
    for (std::uint64_t seed = 1; seed <= kSeeds; ++seed) {
        const auto scenario = Scenario::from_seed(seed);
        at_risk += simulate(scenario, kQuorumLongest).at_risk;
        const auto weaker = simulate(scenario, kQuorum);
        CHECK(weaker.lost() == 0 || weaker.at_risk);
    }
    CHECK(at_risk > 1'000);
}

// Never saying "saved" would also lose nothing, so make sure writes do get through.
void safe_protocol_still_makes_progress() {
    Index saved = 0;
    for (std::uint64_t seed = 1; seed <= 100; ++seed) {
        saved += simulate(Scenario::from_seed(seed), kQuorumLongest).saved;
    }
    CHECK(saved > 100);
}

void perfect_network_loses_nothing() {
    const Scenario scenario{.seed = 1,
                            .crash_at = 200,
                            .write_interval = 5,
                            .link = {.drop_rate = 0.0, .max_delay = 1}};
    for (const Protocol& protocol : kProtocols) {
        const auto outcome = simulate(scenario, protocol);
        CHECK(outcome.saved == 40);
        CHECK(outcome.lost() == 0);
    }
}

void seed_replays_the_same_crash() {
    const auto record = [](std::uint64_t seed) {
        std::vector<std::pair<Tick, Index>> events;
        const auto observer = [&](const Event& event) {
            events.emplace_back(event.at, event.index);
        };
        (void)simulate(Scenario::from_seed(seed), kQuorum, observer);
        return events;
    };
    CHECK(record(29) == record(29));
    CHECK(record(29) != record(30));
}

}  // namespace

int main() {
    quorum_with_longest_log_never_loses_data();
    simulator_catches_the_weaker_protocols();
    safe_protocol_survives_real_danger();
    safe_protocol_still_makes_progress();
    perfect_network_loses_nothing();
    seed_replays_the_same_crash();
}
