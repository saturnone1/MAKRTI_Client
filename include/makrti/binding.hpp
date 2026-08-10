#pragma once

#include <cstddef>
#include <string>
#include <unordered_map>
#include <vector>

#include <makrti/errors.hpp>

namespace makrti {

using Bytes = std::vector<std::byte>;
using RawValues = std::unordered_map<std::string, Bytes>;

enum class MessageKind { Object, Interaction };

template <typename T> struct Binding;

inline const Bytes& require_value(const RawValues& values, const std::string& name) {
    const auto found = values.find(name);
    if (found == values.end()) {
        throw ContractError("Required HLA value is missing: " + name);
    }
    return found->second;
}

} // namespace makrti
