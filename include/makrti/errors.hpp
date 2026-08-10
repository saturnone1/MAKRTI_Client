#pragma once

#include <stdexcept>
#include <string>

#include <makrti/export.hpp>

namespace makrti {

class MAKRTI_API Error : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class MAKRTI_API ConfigurationError final : public Error {
public:
    using Error::Error;
};

class MAKRTI_API ContractError final : public Error {
public:
    using Error::Error;
};

class MAKRTI_API TransportError final : public Error {
public:
    using Error::Error;
};

class MAKRTI_API EncodingError final : public Error {
public:
    using Error::Error;
};

} // namespace makrti
