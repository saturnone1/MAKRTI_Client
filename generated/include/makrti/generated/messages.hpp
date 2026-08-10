// Generated from definitions/fom/Simulation.xml. Do not edit.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace makrti::generated {

enum class EntityStatus : std::int32_t {
    Unknown = 0,
    Active = 1,
    Damaged = 2,
    Destroyed = 3,
};

struct WorldPosition {
    double x{};
    double y{};
    double z{};
};

struct Aircraft {
    std::int32_t entity_id{};
    WorldPosition position{};
    std::string callsign{};
    EntityStatus status{};
};

struct WeaponFire {
    std::int32_t shooter_id{};
    std::int32_t target_id{};
    std::int64_t event_id{};
    std::string weapon_type{};
};

} // namespace makrti::generated
