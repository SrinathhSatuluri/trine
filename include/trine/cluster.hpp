#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "trine/log.hpp"
#include "trine/protocol.hpp"
#include "trine/random.hpp"

namespace trine {

inline constexpr std::size_t kBackups = 2;

// Takes writes, tracks what each backup holds, and decides what counts as saved.
class Primary {
public:
    explicit Primary(AckRule rule) noexcept : rule_(rule) {}

    const Entry& write(std::uint64_t payload);
    void on_ack(std::size_t backup, Index last_index);

    // Everything up to this index has been reported to the client as saved.
    [[nodiscard]] Index saved() const noexcept;

    // Entries the backup has not confirmed yet.
    [[nodiscard]] std::span<const Entry> unconfirmed(std::size_t backup) const;
    [[nodiscard]] const Log& log() const noexcept { return log_; }

private:
    AckRule rule_;
    Log log_;
    std::array<Index, kBackups> confirmed_{};
};

class Backup {
public:
    // Stores what it can and returns the last index it now holds.
    Index on_append(std::span<const Entry> entries);

    [[nodiscard]] const Log& log() const noexcept { return log_; }

private:
    Log log_;
};

// Picks which backup becomes the new primary.
[[nodiscard]] std::size_t promote(PromotionRule rule,
                                  const std::array<Backup, kBackups>& backups,
                                  Random& random);

}  // namespace trine
