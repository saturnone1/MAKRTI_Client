// Generated from the FDD and client bindings. Do not edit.
#include <makrti/generated/bindings.hpp>
#include <makrti/encoding.hpp>

namespace makrti {

RawValues Binding<generated::Aircraft>::encode(const generated::Aircraft& value) {
    RawValues result;
    {
        encoding::Encoder encoder;
        encoder.write_i32_be(value.entity_id);
        result.emplace("EntityId", encoder.take());
    }
    {
        encoding::Encoder encoder;
        encoder.align_to(8);
        encoder.write_f64_be(value.position.x);
        encoder.write_f64_be(value.position.y);
        encoder.write_f64_be(value.position.z);
        result.emplace("Position", encoder.take());
    }
    {
        encoding::Encoder encoder;
        encoder.write_ascii_string(value.callsign);
        result.emplace("Callsign", encoder.take());
    }
    {
        encoding::Encoder encoder;
        encoder.write_i32_be(static_cast<std::int32_t>(value.status));
        result.emplace("Status", encoder.take());
    }
    return result;
}

generated::Aircraft Binding<generated::Aircraft>::decode(const RawValues& values) {
    generated::Aircraft result;
    {
        const auto& bytes = require_value(values, "EntityId");
        encoding::Decoder decoder(bytes);
        result.entity_id = decoder.read_i32_be();
        decoder.require_end();
    }
    {
        const auto& bytes = require_value(values, "Position");
        encoding::Decoder decoder(bytes);
        decoder.align_to(8);
        result.position.x = decoder.read_f64_be();
        result.position.y = decoder.read_f64_be();
        result.position.z = decoder.read_f64_be();
        decoder.require_end();
    }
    {
        const auto& bytes = require_value(values, "Callsign");
        encoding::Decoder decoder(bytes);
        result.callsign = decoder.read_ascii_string();
        decoder.require_end();
    }
    {
        const auto& bytes = require_value(values, "Status");
        encoding::Decoder decoder(bytes);
        result.status = static_cast<generated::EntityStatus>(decoder.read_i32_be());
        decoder.require_end();
    }
    return result;
}

RawValues Binding<generated::WeaponFire>::encode(const generated::WeaponFire& value) {
    RawValues result;
    {
        encoding::Encoder encoder;
        encoder.write_i32_be(value.shooter_id);
        result.emplace("ShooterId", encoder.take());
    }
    {
        encoding::Encoder encoder;
        encoder.write_i32_be(value.target_id);
        result.emplace("TargetId", encoder.take());
    }
    {
        encoding::Encoder encoder;
        encoder.write_i64_be(value.event_id);
        result.emplace("EventId", encoder.take());
    }
    {
        encoding::Encoder encoder;
        encoder.write_ascii_string(value.weapon_type);
        result.emplace("WeaponType", encoder.take());
    }
    return result;
}

generated::WeaponFire Binding<generated::WeaponFire>::decode(const RawValues& values) {
    generated::WeaponFire result;
    {
        const auto& bytes = require_value(values, "ShooterId");
        encoding::Decoder decoder(bytes);
        result.shooter_id = decoder.read_i32_be();
        decoder.require_end();
    }
    {
        const auto& bytes = require_value(values, "TargetId");
        encoding::Decoder decoder(bytes);
        result.target_id = decoder.read_i32_be();
        decoder.require_end();
    }
    {
        const auto& bytes = require_value(values, "EventId");
        encoding::Decoder decoder(bytes);
        result.event_id = decoder.read_i64_be();
        decoder.require_end();
    }
    {
        const auto& bytes = require_value(values, "WeaponType");
        encoding::Decoder decoder(bytes);
        result.weapon_type = decoder.read_ascii_string();
        decoder.require_end();
    }
    return result;
}

} // namespace makrti
