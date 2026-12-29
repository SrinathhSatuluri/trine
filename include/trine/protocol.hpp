#pragma once

#include <array>
#include <string_view>

namespace trine {

// When the primary may tell the client "saved".
enum class AckRule {
    PrimaryOnly,  // As soon as the primary has it.
    Quorum,       // Once two of the three servers have it.
};

// Which backup takes over when the primary dies.
enum class PromotionRule {
    AnySurvivor,
    LongestLog,
};

struct Protocol {
    std::string_view name;
    AckRule ack;
    PromotionRule promotion;
};

inline constexpr std::array kProtocols{
    Protocol{"primary", AckRule::PrimaryOnly, PromotionRule::AnySurvivor},
    Protocol{"quorum", AckRule::Quorum, PromotionRule::AnySurvivor},
    Protocol{"quorum+longest", AckRule::Quorum, PromotionRule::LongestLog},
};

}  // namespace trine
