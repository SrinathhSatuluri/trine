#include "trine/log.hpp"

#include "check.hpp"

using namespace trine;

int main() {
    Log log;
    CHECK(log.last_index() == 0);
    CHECK(log.after(0).empty());

    CHECK(log.append({1, 10}));
    CHECK(log.append({2, 20}));
    CHECK(!log.append({2, 20}));  // Duplicate.
    CHECK(!log.append({4, 40}));  // Gap.
    CHECK(log.last_index() == 2);

    CHECK(log.contains({2, 20}));
    CHECK(!log.contains({2, 99}));  // Right place, wrong data.
    CHECK(!log.contains({0, 0}));
    CHECK(!log.contains({3, 30}));

    CHECK(log.after(1).size() == 1);
    CHECK(log.after(1).front() == (Entry{2, 20}));
    CHECK(log.after(9).empty());
}
