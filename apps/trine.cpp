#include <algorithm>
#include <charconv>
#include <deque>
#include <exception>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "trine/simulation.hpp"

namespace {

using namespace trine;

constexpr std::string_view kUsage =
    "usage:\n"
    "  trine compare [--runs N] [--seed S] [--csv FILE]   crash every protocol N times\n"
    "  trine replay SEED [--protocol NAME] [--tail N]     show one crash step by step\n"
    "\n"
    "protocols: primary, quorum, quorum+longest\n";

struct UsageError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

std::uint64_t parse_number(std::string_view text) {
    std::uint64_t value = 0;
    const char* end = text.data() + text.size();
    const auto [parsed, error] = std::from_chars(text.data(), end, value);
    if (error != std::errc{} || parsed != end) {
        throw UsageError("not a number: " + std::string(text));
    }
    return value;
}

const Protocol& find_protocol(std::string_view name) {
    const auto found = std::ranges::find(kProtocols, name, &Protocol::name);
    if (found == kProtocols.end()) {
        throw UsageError("unknown protocol: " + std::string(name));
    }
    return *found;
}

// Reads arguments left to right. Each command asks for what it understands.
class Arguments {
public:
    explicit Arguments(std::vector<std::string_view> values)
        : values_(std::move(values)) {}

    [[nodiscard]] bool done() const { return next_ == values_.size(); }

    std::string_view take(std::string_view what) {
        if (done()) throw UsageError("missing " + std::string(what));
        return values_[next_++];
    }

private:
    std::vector<std::string_view> values_;
    std::size_t next_ = 0;
};

void write_csv_row(std::ostream& out, const Scenario& scenario, const Protocol& protocol,
                   const Outcome& outcome) {
    out << scenario.seed << ',' << protocol.name << ',' << scenario.crash_at << ','
        << scenario.write_interval << ',' << scenario.link.max_delay << ','
        << scenario.link.drop_rate << ',' << outcome.saved << ',' << outcome.recovered
        << '\n';
}

int compare(Arguments& arguments) {
    std::uint64_t runs = 10'000;
    std::uint64_t first_seed = 1;
    std::optional<std::string> csv_path;
    while (!arguments.done()) {
        const auto option = arguments.take("option");
        if (option == "--runs") {
            runs = parse_number(arguments.take("run count"));
        } else if (option == "--seed") {
            first_seed = parse_number(arguments.take("seed"));
        } else if (option == "--csv") {
            csv_path = arguments.take("file name");
        } else {
            throw UsageError("unknown option: " + std::string(option));
        }
    }
    if (runs == 0) throw UsageError("--runs must be at least 1");

    std::ofstream csv;
    if (csv_path) {
        csv.open(*csv_path);
        if (!csv) throw std::runtime_error("cannot write " + *csv_path);
        csv << "seed,protocol,crash_at,write_interval,max_delay,drop_rate,saved,"
               "recovered\n";
    }

    std::cout << std::left << std::setw(18) << "protocol" << std::right << std::setw(10)
              << "crashes" << std::setw(10) << "at risk" << std::setw(12) << "lost data"
              << std::setw(16) << "entries lost" << "   first bad seed\n";
    for (const Protocol& protocol : kProtocols) {
        std::uint64_t at_risk = 0;
        std::uint64_t failures = 0;
        std::uint64_t entries_lost = 0;
        std::optional<std::uint64_t> first_failure;
        for (std::uint64_t run = 0; run < runs; ++run) {
            const auto scenario = Scenario::from_seed(first_seed + run);
            const auto outcome = simulate(scenario, protocol);
            at_risk += outcome.at_risk;
            if (outcome.lost() > 0) {
                ++failures;
                entries_lost += outcome.lost();
                if (!first_failure) first_failure = scenario.seed;
            }
            if (csv_path) write_csv_row(csv, scenario, protocol, outcome);
        }
        std::cout << std::left << std::setw(18) << protocol.name << std::right
                  << std::setw(10) << runs << std::setw(10) << at_risk << std::setw(12)
                  << failures << std::setw(16) << entries_lost << "   "
                  << (first_failure ? std::to_string(*first_failure) : "none") << '\n';
    }
    if (csv_path && !csv.flush()) throw std::runtime_error("failed writing " + *csv_path);
    return 0;
}

std::string describe(const Event& event) {
    const auto entry = std::to_string(event.index);
    const auto backup = "backup " + std::to_string(event.backup + 1);
    switch (event.kind) {
        case Event::Kind::Write:
            return "primary writes entry " + entry;
        case Event::Kind::Drop:
            return "network drops entry " + entry + " on its way to " + backup;
        case Event::Kind::Store:
            return backup + " now holds 1 to " + entry;
        case Event::Kind::Saved:
            return "client is told 1 to " + entry + " are saved";
        case Event::Kind::Crash:
            return "PRIMARY DIES";
        case Event::Kind::Promote:
            return backup + " takes over, holding 1 to " + entry;
    }
    return {};
}

int replay(Arguments& arguments) {
    const auto seed = parse_number(arguments.take("seed"));
    const Protocol* protocol = &find_protocol("quorum");
    std::uint64_t tail = 16;
    while (!arguments.done()) {
        const auto option = arguments.take("option");
        if (option == "--protocol") {
            protocol = &find_protocol(arguments.take("protocol name"));
        } else if (option == "--tail") {
            tail = parse_number(arguments.take("event count"));
        } else {
            throw UsageError("unknown option: " + std::string(option));
        }
    }

    const auto scenario = Scenario::from_seed(seed);
    std::deque<Event> events;
    const auto outcome = simulate(scenario, *protocol, [&](const Event& event) {
        events.push_back(event);
        if (events.size() > tail) events.pop_front();
    });

    std::cout << "seed " << seed << ", " << protocol->name << ": write every "
              << scenario.write_interval << " ticks, delay up to "
              << scenario.link.max_delay << ", " << std::fixed << std::setprecision(0)
              << scenario.link.drop_rate * 100 << "% dropped\n\n";
    for (const Event& event : events) {
        std::cout << std::setw(6) << event.at << "  " << describe(event) << '\n';
    }
    std::cout << "\nsaved " << outcome.saved << ", recovered " << outcome.recovered
              << ", lost " << outcome.lost() << '\n';
    return 0;
}

int run(Arguments arguments) {
    const auto command = arguments.take("command");
    if (command == "compare") return compare(arguments);
    if (command == "replay") return replay(arguments);
    throw UsageError("unknown command: " + std::string(command));
}

}  // namespace

int main(int argc, char** argv) {
    try {
        return run(Arguments({argv + 1, argv + argc}));
    } catch (const UsageError& error) {
        std::cerr << "trine: " << error.what() << "\n\n" << kUsage;
        return 2;
    } catch (const std::exception& error) {
        std::cerr << "trine: " << error.what() << '\n';
        return 1;
    }
}
