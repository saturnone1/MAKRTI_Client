#pragma once

#include <filesystem>
#include <optional>
#include <string>

#include <makrti/export.hpp>

namespace makrti {

enum class TransportKind { Mock, External };
enum class CallbackMode { Evoked };
enum class LogLevel { Trace, Debug, Info, Warning, Error };

struct ClientOptions {
    std::optional<TransportKind> transport;
    std::optional<std::string> federation_name;
    std::optional<std::string> federate_name;
    std::optional<std::string> federate_type;
    std::optional<std::filesystem::path> fdd_path;
    std::optional<std::filesystem::path> bindings_path;
    std::optional<std::filesystem::path> rid_path;
    std::optional<CallbackMode> callback_mode;
    std::optional<LogLevel> log_level;
};

struct Configuration {
    TransportKind transport{TransportKind::Mock};
    std::string federation_name{"SimulationFederation"};
    std::string federate_name{"MAKRTIClient"};
    std::string federate_type{"MAKRTIClient"};
    std::filesystem::path fdd_path;
    std::filesystem::path bindings_path;
    std::filesystem::path rid_path;
    CallbackMode callback_mode{CallbackMode::Evoked};
    LogLevel log_level{LogLevel::Info};
};

MAKRTI_API Configuration load_configuration(const std::filesystem::path& profile,
                                            const ClientOptions& options = {});
MAKRTI_API void validate_configuration(const Configuration& configuration,
                                       bool require_runtime_files = true);
MAKRTI_API std::string to_string(TransportKind value);
MAKRTI_API std::string to_string(LogLevel value);

} // namespace makrti
