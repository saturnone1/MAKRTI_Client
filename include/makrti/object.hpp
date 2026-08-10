#pragma once

#include <string>

#include <makrti/transport.hpp>

namespace makrti {

struct ObjectInstance {
    ObjectHandle handle{};
    std::string class_name;
    std::string instance_name;
};

} // namespace makrti
