// Writes the data behind viewer/index.html: 400 real runs with their events, and the
// chance of losing data across a grid of network conditions.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <thread>
#include <vector>

#include "trine/simulation.hpp"

namespace {

using namespace trine;

constexpr std::uint64_t kRuns = 400;
constexpr int kTrials = 2'000;

// The third protocol never loses data, so only the first two need a grid.
constexpr std::size_t kLossyProtocols = 2;
constexpr std::array<Tick, 6> kCrashTimes{0, 20, 45, 80, 130, 200};
constexpr std::size_t kDelaySteps = 11;
constexpr std::size_t kDropSteps = 11;
constexpr std::size_t kIntervalSteps = 14;
constexpr std::size_t kCells =
    kCrashTimes.size() * kDelaySteps * kDropSteps * kIntervalSteps;

// Writes values separated by commas. The viewer reads the result as an array.
class List {
public:
    explicit List(std::ostream& out) : out_(out) { out_ << '['; }
    ~List() { out_ << ']'; }
    List(const List&) = delete;
    List& operator=(const List&) = delete;

    std::ostream& next(std::string_view separator = ",") {
        if (!first_) out_ << separator;
        first_ = false;
        return out_;
    }

private:
    std::ostream& out_;
    bool first_ = true;
};

void write_run(std::ostream& out, std::uint64_t seed) {
    const auto scenario = Scenario::from_seed(seed);
    out << "{\"s\":" << seed << ",\"c\":" << scenario.crash_at
        << ",\"w\":" << scenario.write_interval << ",\"d\":" << scenario.link.max_delay
        << ",\"p\":" << scenario.link.drop_rate << ",\"o\":";
    {
        List outcomes(out);
        for (const Protocol& protocol : kProtocols) {
            const auto outcome = simulate(scenario, protocol);
            outcomes.next() << '[' << outcome.saved << ',' << outcome.recovered << ','
                            << outcome.promoted << ']';
        }
    }
    out << ",\"e\":";
    {
        List events(out);
        (void)simulate(scenario, kProtocols[1], [&](const Event& event) {
            events.next() << event.at << ',' << static_cast<int>(event.kind) << ','
                          << event.backup << ',' << event.index;
        });
    }
    out << '}';
}

// Cells are laid out by crash time, then delay, then drop rate, then write interval.
Scenario sample(std::size_t cell, Random& random) {
    const auto interval = cell % kIntervalSteps;
    const auto drop = cell / kIntervalSteps % kDropSteps;
    const auto delay = cell / kIntervalSteps / kDropSteps % kDelaySteps;
    const auto time = cell / kIntervalSteps / kDropSteps / kDelaySteps;
    Scenario scenario{};
    scenario.seed = random.next();
    // Spreading crashes over a window averages out the resend cycle.
    scenario.crash_at = kCrashTimes.at(time) + random.between(1, 40);
    scenario.write_interval = 2 + static_cast<Tick>(interval * 38 / (kIntervalSteps - 1));
    scenario.link.drop_rate = static_cast<double>(drop) * 0.06;
    scenario.link.max_delay = 1 + static_cast<Tick>((delay * 39 + 5) / 10);
    return scenario;
}

// Losses per thousand crashes, one protocol after the other.
std::vector<int> measure_losses() {
    std::vector<int> losses(kLossyProtocols * kCells);
    const std::size_t workers = std::max(1U, std::thread::hardware_concurrency());
    std::vector<std::thread> threads;
    for (std::size_t worker = 0; worker < workers; ++worker) {
        // Each worker owns its own cells, so no two threads write the same element.
        threads.emplace_back([&losses, worker, workers] {
            for (std::size_t cell = worker; cell < kCells; cell += workers) {
                std::array<int, kLossyProtocols> failures{};
                Random random(cell);
                for (int trial = 0; trial < kTrials; ++trial) {
                    const auto scenario = sample(cell, random);
                    for (std::size_t p = 0; p < kLossyProtocols; ++p) {
                        failures.at(p) += simulate(scenario, kProtocols.at(p)).lost() > 0;
                    }
                }
                for (std::size_t p = 0; p < kLossyProtocols; ++p) {
                    losses.at(p * kCells + cell) = failures.at(p) * 1000 / kTrials;
                }
            }
        });
    }
    for (std::thread& thread : threads) thread.join();
    return losses;
}

void export_data(std::ostream& out) {
    out << "window.TRINE = {\"runs\":";
    {
        List runs(out);
        for (std::uint64_t seed = 1; seed <= kRuns; ++seed) {
            write_run(runs.next(",\n"), seed);
        }
    }
    out << ",\n\"T\":";
    {
        List times(out);
        for (const Tick time : kCrashTimes) times.next() << time;
    }
    out << ",\n\"dim\":[" << kCrashTimes.size() << ',' << kDelaySteps << ',' << kDropSteps
        << ',' << kIntervalSteps << "],\n\"loss\":";
    {
        List cells(out);
        for (const int loss : measure_losses()) cells.next() << loss;
    }
    out << "};\n";
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "usage: export_viewer FILE\n";
        return 2;
    }
    try {
        std::ofstream out(argv[1]);
        if (!out) throw std::runtime_error("cannot write the output file");
        export_data(out);
        if (!out.flush()) throw std::runtime_error("failed writing the output file");
    } catch (const std::exception& error) {
        std::cerr << "export_viewer: " << error.what() << '\n';
        return 1;
    }
}
