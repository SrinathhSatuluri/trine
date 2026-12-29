#include "trine/log.hpp"

#include <algorithm>

namespace trine {

bool Log::append(const Entry& entry) {
    if (entry.index != last_index() + 1) return false;
    entries_.push_back(entry);
    return true;
}

bool Log::contains(const Entry& entry) const noexcept {
    return entry.index >= 1 && entry.index <= last_index() &&
           entries_[entry.index - 1] == entry;
}

std::span<const Entry> Log::after(Index index) const noexcept {
    return entries().subspan(std::min<std::size_t>(index, entries_.size()));
}

}  // namespace trine
