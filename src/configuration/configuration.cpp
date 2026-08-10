#include <makrti/configuration.hpp>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

#include <makrti/errors.hpp>

namespace {

std::string trim(std::string value) {
    const auto not_space = [](unsigned char character) { return !std::isspace(character); };
    value.erase(value.begin(), std::find_if(value.begin(), value.end(), not_space));
    value.erase(std::find_if(value.rbegin(), value.rend(), not_space).base(), value.end());
    return value;
}

std::optional<std::string> element(const std::string& xml, const std::string& name) {
    const auto open = "<" + name + ">";
    const auto close = "</" + name + ">";
    const auto begin = xml.find(open);
    if (begin == std::string::npos) return std::nullopt;
    const auto content_begin = begin + open.size();
    const auto end = xml.find(close, content_begin);
    if (end == std::string::npos) throw makrti::ConfigurationError("Unclosed XML element: " + name);
    return trim(xml.substr(content_begin, end - content_begin));
}

void validate_profile_elements(const std::string& xml) {
    const std::unordered_set<std::string> allowed{
        "makrti_client", "transport", "hla_standard", "federation_name", "federate_name",
        "federate_type", "fdd_path", "bindings_path", "rid_path", "callback_mode", "log_level",
    };
    std::unordered_map<std::string, std::size_t> counts;
    std::size_t cursor = 0;
    while ((cursor = xml.find('<', cursor)) != std::string::npos) {
        if (xml.compare(cursor, 4, "<!--") == 0) {
            const auto comment_end = xml.find("-->", cursor + 4);
            if (comment_end == std::string::npos) {
                throw makrti::ConfigurationError("Unclosed XML comment");
            }
            cursor = comment_end + 3;
            continue;
        }
        const auto end = xml.find('>', cursor + 1);
        if (end == std::string::npos) throw makrti::ConfigurationError("Unclosed XML tag");
        auto tag = trim(xml.substr(cursor + 1, end - cursor - 1));
        cursor = end + 1;
        if (tag.empty() || tag[0] == '/' || tag[0] == '?' || tag[0] == '!') continue;
        const auto separator = tag.find_first_of(" \t\r\n/");
        const auto name = tag.substr(0, separator);
        if (allowed.find(name) == allowed.end()) {
            throw makrti::ConfigurationError("Unknown configuration element: " + name);
        }
        if (++counts[name] > 1) {
            throw makrti::ConfigurationError("Duplicate configuration element: " + name);
        }
    }
}

std::optional<std::string> environment(const char* name) {
#ifdef _MSC_VER
    char* value = nullptr;
    std::size_t size = 0;
    if (_dupenv_s(&value, &size, name) != 0 || !value) return std::nullopt;
    std::string result(value);
    std::free(value);
    if (result.empty()) return std::nullopt;
    return result;
#else
    const auto* value = std::getenv(name);
    if (!value || !*value) return std::nullopt;
    return std::string(value);
#endif
}

makrti::TransportKind parse_transport(const std::string& value) {
    if (value == "Mock") return makrti::TransportKind::Mock;
    if (value == "External") return makrti::TransportKind::External;
    throw makrti::ConfigurationError("Unsupported transport: " + value);
}

makrti::LogLevel parse_log_level(const std::string& value) {
    if (value == "Trace") return makrti::LogLevel::Trace;
    if (value == "Debug") return makrti::LogLevel::Debug;
    if (value == "Info") return makrti::LogLevel::Info;
    if (value == "Warning") return makrti::LogLevel::Warning;
    if (value == "Error") return makrti::LogLevel::Error;
    throw makrti::ConfigurationError("Unsupported log level: " + value);
}

std::filesystem::path resolve_path(const std::filesystem::path& base, const std::string& value) {
    std::filesystem::path path(value);
    if (path.is_relative()) path = base / path;
    return std::filesystem::weakly_canonical(path);
}

} // namespace

namespace makrti {

Configuration load_configuration(const std::filesystem::path& profile,
                                 const ClientOptions& options) {
    std::ifstream stream(profile);
    if (!stream) throw ConfigurationError("Cannot open configuration profile: " + profile.string());
    std::ostringstream buffer;
    buffer << stream.rdbuf();
    const auto xml = buffer.str();
    validate_profile_elements(xml);
    if (xml.find("<makrti_client>") == std::string::npos) {
        throw ConfigurationError("Configuration root must be <makrti_client>");
    }
    if (const auto standard = element(xml, "hla_standard"); standard && *standard != "IEEE1516-2000") {
        throw ConfigurationError("Only IEEE1516-2000 is supported");
    }

    Configuration result;
    const auto base = std::filesystem::absolute(profile).parent_path();
    if (const auto value = element(xml, "transport")) result.transport = parse_transport(*value);
    if (const auto value = element(xml, "federation_name")) result.federation_name = *value;
    if (const auto value = element(xml, "federate_name")) result.federate_name = *value;
    if (const auto value = element(xml, "federate_type")) result.federate_type = *value;
    if (const auto value = element(xml, "fdd_path")) result.fdd_path = resolve_path(base, *value);
    if (const auto value = element(xml, "bindings_path")) result.bindings_path = resolve_path(base, *value);
    if (const auto value = element(xml, "rid_path")) result.rid_path = resolve_path(base, *value);
    if (const auto value = element(xml, "callback_mode"); value && *value != "Evoked") {
        throw ConfigurationError("Only Evoked callback mode is supported");
    }
    if (const auto value = element(xml, "log_level")) result.log_level = parse_log_level(*value);

    if (const auto value = environment("MAKRTI_FEDERATION_NAME")) result.federation_name = *value;
    if (const auto value = environment("MAKRTI_FEDERATE_NAME")) result.federate_name = *value;
    if (const auto value = environment("MAKRTI_FEDERATE_TYPE")) result.federate_type = *value;
    if (const auto value = environment("MAKRTI_FDD_PATH")) result.fdd_path = std::filesystem::absolute(*value);
    if (const auto value = environment("MAKRTI_BINDINGS_PATH")) result.bindings_path = std::filesystem::absolute(*value);
    if (const auto value = environment("MAKRTI_RID_FILE")) result.rid_path = std::filesystem::absolute(*value);
    if (const auto value = environment("MAKRTI_LOG_LEVEL")) result.log_level = parse_log_level(*value);
    if (const auto value = environment("MAKRTI_CALLBACK_MODE"); value && *value != "Evoked") {
        throw ConfigurationError("Only Evoked callback mode is supported");
    }

    if (options.transport) result.transport = *options.transport;
    if (options.federation_name) result.federation_name = *options.federation_name;
    if (options.federate_name) result.federate_name = *options.federate_name;
    if (options.federate_type) result.federate_type = *options.federate_type;
    if (options.fdd_path) result.fdd_path = std::filesystem::absolute(*options.fdd_path);
    if (options.bindings_path) result.bindings_path = std::filesystem::absolute(*options.bindings_path);
    if (options.rid_path) result.rid_path = std::filesystem::absolute(*options.rid_path);
    if (options.callback_mode) result.callback_mode = *options.callback_mode;
    if (options.log_level) result.log_level = *options.log_level;
    validate_configuration(result);
    return result;
}

void validate_configuration(const Configuration& configuration, bool require_runtime_files) {
    if (configuration.federation_name.empty()) throw ConfigurationError("federation_name is required");
    if (configuration.federate_name.empty()) throw ConfigurationError("federate_name is required");
    if (configuration.federate_type.empty()) throw ConfigurationError("federate_type is required");
    if (configuration.fdd_path.empty()) throw ConfigurationError("fdd_path is required");
    if (configuration.bindings_path.empty()) throw ConfigurationError("bindings_path is required");
    if (require_runtime_files && !std::filesystem::is_regular_file(configuration.fdd_path)) {
        throw ConfigurationError("FDD file does not exist: " + configuration.fdd_path.string());
    }
    if (require_runtime_files && !std::filesystem::is_regular_file(configuration.bindings_path)) {
        throw ConfigurationError("Bindings file does not exist: " + configuration.bindings_path.string());
    }
    if (require_runtime_files && !configuration.rid_path.empty() &&
        !std::filesystem::is_regular_file(configuration.rid_path)) {
        throw ConfigurationError("RID file does not exist: " + configuration.rid_path.string());
    }
}

std::string to_string(TransportKind value) {
    return value == TransportKind::Mock ? "Mock" : "External";
}

std::string to_string(LogLevel value) {
    switch (value) {
    case LogLevel::Trace: return "Trace";
    case LogLevel::Debug: return "Debug";
    case LogLevel::Info: return "Info";
    case LogLevel::Warning: return "Warning";
    case LogLevel::Error: return "Error";
    }
    return "Unknown";
}

} // namespace makrti
