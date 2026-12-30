#include "trine/simulation.hpp"

#include <algorithm>
#include <array>
#include <span>
#include <utility>

namespace trine {
namespace {

constexpr Tick kResendInterval = 20;
// Time to notice the crash. Messages already in flight can still land during it.
constexpr Tick kFailoverDelay = 10;

class Simulation {
public:
    Simulation(const Scenario& scenario, const Protocol& protocol,
               const Observer& observer)
        : scenario_(scenario),
          protocol_(protocol),
          observer_(observer),
          random_(scenario.seed),
          network_(scenario.link, Random(random_.next())),
          primary_(protocol.ack) {}

    Outcome run() {
        for (; now_ < scenario_.crash_at; ++now_) {
            deliver(true);
            if (now_ % scenario_.write_interval == 0) write();
            if (now_ % kResendInterval == 0) resend();
            report_saved();
        }
        emit(Event::Kind::Crash, 0, reported_);
        for (const Tick failover = now_ + kFailoverDelay; now_ < failover; ++now_) {
            deliver(false);
        }
        return fail_over();
    }

private:
    void write() {
        const Entry entry = primary_.write(random_.next());
        emit(Event::Kind::Write, 0, entry.index);
        for (std::size_t backup = 0; backup < kBackups; ++backup) {
            send_entries(backup, {&entry, 1});
        }
    }

    void resend() {
        for (std::size_t backup = 0; backup < kBackups; ++backup) {
            const auto entries = primary_.unconfirmed(backup);
            if (!entries.empty()) send_entries(backup, entries);
        }
    }

    void send_entries(std::size_t backup, std::span<const Entry> entries) {
        const Index last = entries.back().index;
        if (!network_.send(now_, Append{backup, {entries.begin(), entries.end()}})) {
            emit(Event::Kind::Drop, backup, last);
        }
    }

    void deliver(bool primary_alive) {
        while (const auto message = network_.receive(now_)) {
            if (const auto* append = std::get_if<Append>(&*message)) {
                store(*append);
            } else if (primary_alive) {
                const auto& ack = std::get<Ack>(*message);
                primary_.on_ack(ack.backup, ack.last_index);
            }
        }
    }

    void store(const Append& append) {
        Backup& backup = backups_.at(append.backup);
        const Index before = backup.log().last_index();
        const Index last = backup.on_append(append.entries);
        if (last > before) emit(Event::Kind::Store, append.backup, last);
        network_.send(now_, Ack{append.backup, last});
    }

    void report_saved() {
        if (primary_.saved() == reported_) return;
        reported_ = primary_.saved();
        emit(Event::Kind::Saved, 0, reported_);
    }

    Outcome fail_over() {
        const std::size_t chosen = promote(protocol_.promotion, backups_, random_);
        const Log& survivor = backups_.at(chosen).log();
        emit(Event::Kind::Promote, chosen, survivor.last_index());

        const auto saved = primary_.log().entries().first(reported_);
        const auto recovered = std::ranges::count_if(
            saved, [&](const Entry& entry) { return survivor.contains(entry); });
        const bool at_risk = std::ranges::any_of(backups_, [&](const Backup& backup) {
            return backup.log().last_index() < reported_;
        });
        return {reported_, static_cast<Index>(recovered), chosen, at_risk};
    }

    void emit(Event::Kind kind, std::size_t backup, Index index) const {
        if (observer_) observer_({now_, kind, backup, index});
    }

    const Scenario& scenario_;
    const Protocol& protocol_;
    const Observer& observer_;
    Random random_;
    Network network_;
    Primary primary_;
    std::array<Backup, kBackups> backups_;
    Tick now_ = 0;
    Index reported_ = 0;
};

}  // namespace

Scenario Scenario::from_seed(std::uint64_t seed) {
    Random random(seed);
    Scenario scenario{};
    scenario.seed = seed;
    scenario.crash_at = random.between(100, 400);
    scenario.write_interval = random.between(2, 40);
    scenario.link.drop_rate = random.unit() * 0.6;
    scenario.link.max_delay = random.between(1, 40);
    return scenario;
}

Outcome simulate(const Scenario& scenario, const Protocol& protocol,
                 const Observer& observer) {
    return Simulation(scenario, protocol, observer).run();
}

}  // namespace trine
