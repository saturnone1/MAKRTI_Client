#pragma once

#include <stdexcept>
#include <string>

namespace makrti {

class Error : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class ConfigurationError final : public Error {
public:
    using Error::Error;
};

class ContractError final : public Error {
public:
    using Error::Error;
};

class TransportError final : public Error {
public:
    using Error::Error;
};

class EncodingError final : public Error {
public:
    using Error::Error;
};

} // namespace makrti
