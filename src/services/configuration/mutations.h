#pragma once
#include "configuration.h"
#include "../../network/commands.h"

namespace services {
enum class MutationKind { Invalid, Hallway, Lighting, Curtains, Create, Update, Delete, Enable };
struct Mutation {
    MutationKind kind;
    std::uint32_t revision;
    std::uint32_t id;
    Schedule schedule;
    std::uint32_t timeoutMs;
    m2::Config lighting;
    m2::LightingState preference;
    bool automatic;
    unsigned darkLux;
    unsigned brightLux;
    std::uint32_t stableMs;
    std::uint32_t cooldownMs;
};
dashboard::ParseResult parseMutation(bool schedules, const char* body, std::size_t size, Mutation&);
ChangeResult stageMutation(const Configuration& current, const Mutation&, Configuration& candidate, std::uint32_t& id);
}  // namespace services
