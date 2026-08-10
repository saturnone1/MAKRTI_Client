// Generated from the FDD and client bindings. Do not edit.
#pragma once

#include <makrti/binding.hpp>
#include <makrti/export.hpp>
#include <makrti/generated/messages.hpp>

namespace makrti {

template <> struct MAKRTI_API Binding<generated::Aircraft> {
    static constexpr MessageKind kind = MessageKind::Object;
    static constexpr const char* name = "HLAobjectRoot.Aircraft";
    static RawValues encode(const generated::Aircraft& value);
    static generated::Aircraft decode(const RawValues& values);
};

template <> struct MAKRTI_API Binding<generated::WeaponFire> {
    static constexpr MessageKind kind = MessageKind::Interaction;
    static constexpr const char* name = "HLAinteractionRoot.WeaponFire";
    static RawValues encode(const generated::WeaponFire& value);
    static generated::WeaponFire decode(const RawValues& values);
};

} // namespace makrti
