#include "trine/cluster.hpp"

#include <algorithm>

namespace trine {

const Entry& Primary::write(std::uint64_t payload) {
    log_.append({log_.last_index() + 1, payload});
    return log_.entries().back();
}

void Primary::on_ack(std::size_t backup, Index last_index) {
    // Acks can arrive out of order, so an old one must never move us backwards.
    confirmed_.at(backup) = std::max(confirmed_.at(backup), last_index);
}

Index Primary::saved() const noexcept {
    if (rule_ == AckRule::PrimaryOnly) return log_.last_index();
    // The primary plus any one backup is two of three.
    return *std::ranges::max_element(confirmed_);
}

std::span<const Entry> Primary::unconfirmed(std::size_t backup) const {
    return log_.after(confirmed_.at(backup));
}

Index Backup::on_append(std::span<const Entry> entries) {
    // The log refuses duplicates and gaps. A later resend fills any gap.
    for (const Entry& entry : entries) log_.append(entry);
    return log_.last_index();
}

std::size_t promote(PromotionRule rule, const std::array<Backup, kBackups>& backups,
                    Random& random) {
    if (rule == PromotionRule::AnySurvivor) {
        return static_cast<std::size_t>(random.between(0, kBackups - 1));
    }
    const auto longest = std::ranges::max_element(
        backups, {}, [](const Backup& backup) { return backup.log().last_index(); });
    return static_cast<std::size_t>(longest - backups.begin());
}

}  // namespace trine
