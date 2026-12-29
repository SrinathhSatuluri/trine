#include "trine/cluster.hpp"

#include "check.hpp"

using namespace trine;

namespace {

void primary_only_saves_at_once() {
    Primary primary(AckRule::PrimaryOnly);
    primary.write(10);
    CHECK(primary.saved() == 1);
}

void quorum_waits_for_one_backup() {
    Primary primary(AckRule::Quorum);
    primary.write(10);
    primary.write(20);
    CHECK(primary.saved() == 0);
    primary.on_ack(1, 2);
    CHECK(primary.saved() == 2);
    CHECK(primary.unconfirmed(0).size() == 2);
    CHECK(primary.unconfirmed(1).empty());
}

void late_ack_never_moves_backwards() {
    Primary primary(AckRule::Quorum);
    primary.write(10);
    primary.write(20);
    primary.on_ack(0, 2);
    primary.on_ack(0, 1);
    CHECK(primary.saved() == 2);
}

void backup_waits_for_the_missing_entry() {
    Backup backup;
    const std::array second{Entry{2, 20}};
    const std::array both{Entry{1, 10}, Entry{2, 20}};
    CHECK(backup.on_append(second) == 0);
    CHECK(backup.on_append(both) == 2);
    CHECK(backup.on_append(both) == 2);
}

void longest_log_wins_promotion() {
    std::array<Backup, kBackups> backups;
    const std::array first{Entry{1, 10}};
    Random random(1);
    backups[1].on_append(first);
    CHECK(promote(PromotionRule::LongestLog, backups, random) == 1);
}

}  // namespace

int main() {
    primary_only_saves_at_once();
    quorum_waits_for_one_backup();
    late_ack_never_moves_backwards();
    backup_waits_for_the_missing_entry();
    longest_log_wins_promotion();
}
