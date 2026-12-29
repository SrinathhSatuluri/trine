#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace trine {

// Position in the log. The first entry is 1, so 0 means "nothing yet".
using Index = std::uint64_t;

struct Entry {
    Index index;
    std::uint64_t payload;

    bool operator==(const Entry&) const = default;
};

// An append only sequence with no gaps.
class Log {
public:
    // Accepts the entry only if it comes right after the current last one.
    bool append(const Entry& entry);

    [[nodiscard]] Index last_index() const noexcept { return entries_.size(); }
    [[nodiscard]] bool contains(const Entry& entry) const noexcept;
    [[nodiscard]] std::span<const Entry> entries() const noexcept { return entries_; }

    // Every entry with an index greater than `index`.
    [[nodiscard]] std::span<const Entry> after(Index index) const noexcept;

private:
    std::vector<Entry> entries_;
};

}  // namespace trine
