#include <makrti/c_api.h>

#include <exception>
#include <filesystem>
#include <memory>
#include <new>
#include <optional>
#include <string>
#include <utility>

#include <makrti/makrti.hpp>

struct makrti_client_t {
    explicit makrti_client_t(makrti::Configuration configuration)
        : value(std::move(configuration), makrti::make_mock_transport()) {}
    makrti::Client value;
};

struct makrti_subscription_t {
    explicit makrti_subscription_t(makrti::Subscription&& subscription)
        : value(std::move(subscription)) {}
    makrti::Subscription value;
};

namespace {

thread_local std::string last_error;

makrti_result_t translate_exception() noexcept {
    try {
        throw;
    } catch (const makrti::ConfigurationError& error) {
        last_error = error.what();
        return MAKRTI_CONFIGURATION_ERROR;
    } catch (const makrti::ContractError& error) {
        last_error = error.what();
        return MAKRTI_CONTRACT_ERROR;
    } catch (const makrti::TransportError& error) {
        last_error = error.what();
        return MAKRTI_TRANSPORT_ERROR;
    } catch (const makrti::EncodingError& error) {
        last_error = error.what();
        return MAKRTI_ENCODING_ERROR;
    } catch (const std::invalid_argument& error) {
        last_error = error.what();
        return MAKRTI_INVALID_ARGUMENT;
    } catch (const std::exception& error) {
        last_error = error.what();
        return MAKRTI_INTERNAL_ERROR;
    } catch (...) {
        last_error = "Unknown native exception";
        return MAKRTI_INTERNAL_ERROR;
    }
}

template <typename Callback>
makrti_result_t protect(Callback&& callback) noexcept {
    try {
        last_error.clear();
        callback();
        return MAKRTI_OK;
    } catch (...) {
        return translate_exception();
    }
}

makrti_result_t invalid(const char* message) noexcept {
    last_error = message;
    return MAKRTI_INVALID_ARGUMENT;
}

bool valid_status(int32_t value) noexcept {
    return value >= MAKRTI_ENTITY_UNKNOWN && value <= MAKRTI_ENTITY_DESTROYED;
}

makrti::generated::Aircraft to_cpp(const makrti_aircraft_t& value) {
    if (!value.callsign) throw std::invalid_argument("Aircraft callsign is null");
    if (!valid_status(value.status)) throw std::invalid_argument("Aircraft status is invalid");
    return {value.entity_id,
            {value.position_x, value.position_y, value.position_z},
            value.callsign,
            static_cast<makrti::generated::EntityStatus>(value.status)};
}

makrti::generated::WeaponFire to_cpp(const makrti_weapon_fire_t& value) {
    if (!value.weapon_type) throw std::invalid_argument("Weapon type is null");
    return {value.shooter_id, value.target_id, value.event_id, value.weapon_type};
}

makrti_object_event_t to_c(makrti::ObjectEvent event) noexcept {
    switch (event) {
    case makrti::ObjectEvent::Discovered: return MAKRTI_OBJECT_DISCOVERED;
    case makrti::ObjectEvent::Updated: return MAKRTI_OBJECT_UPDATED;
    case makrti::ObjectEvent::Removed: return MAKRTI_OBJECT_REMOVED;
    }
    return MAKRTI_OBJECT_UPDATED;
}

} // namespace

extern "C" {

#ifndef MAKRTI_VERSION
#define MAKRTI_VERSION "development"
#endif

const char* MAKRTI_C_CALL makrti_version(void) { return MAKRTI_VERSION; }

const char* MAKRTI_C_CALL makrti_last_error_message(void) { return last_error.c_str(); }

makrti_result_t MAKRTI_C_CALL makrti_client_create_mock(
    const char* configuration_path, makrti_client_t** client) {
    if (!configuration_path || !client) return invalid("Configuration path and output client are required");
    *client = nullptr;
    return protect([&] {
        auto configuration = makrti::load_configuration(std::filesystem::u8path(configuration_path));
        if (configuration.transport != makrti::TransportKind::Mock) {
            throw makrti::ConfigurationError("Mock client requires a Mock configuration profile");
        }
        *client = new makrti_client_t(std::move(configuration));
    });
}

void MAKRTI_C_CALL makrti_client_destroy(makrti_client_t* client) { delete client; }

makrti_result_t MAKRTI_C_CALL makrti_client_connect(makrti_client_t* client) {
    if (!client) return invalid("Client is null");
    return protect([&] { client->value.connect(); });
}

void MAKRTI_C_CALL makrti_client_disconnect(makrti_client_t* client) {
    if (client) client->value.disconnect();
}

int32_t MAKRTI_C_CALL makrti_client_is_connected(const makrti_client_t* client) {
    return client && client->value.connected() ? 1 : 0;
}

makrti_result_t MAKRTI_C_CALL makrti_client_register_aircraft(
    makrti_client_t* client, const char* instance_name, uint64_t* object_handle) {
    if (!client || !instance_name || !object_handle) {
        return invalid("Client, instance name and object handle output are required");
    }
    return protect([&] {
        *object_handle = client->value
                             .register_object<makrti::generated::Aircraft>(instance_name)
                             .handle;
    });
}

makrti_result_t MAKRTI_C_CALL makrti_client_update_aircraft(
    makrti_client_t* client, uint64_t object_handle, const char* instance_name,
    const makrti_aircraft_t* value) {
    if (!client || !instance_name || !value) return invalid("Aircraft update arguments are null");
    return protect([&] {
        const makrti::ObjectInstance object{
            object_handle, makrti::Binding<makrti::generated::Aircraft>::name, instance_name};
        client->value.update(object, to_cpp(*value));
    });
}

makrti_result_t MAKRTI_C_CALL makrti_client_delete_aircraft(
    makrti_client_t* client, uint64_t object_handle, const char* instance_name) {
    if (!client || !instance_name) return invalid("Aircraft delete arguments are null");
    return protect([&] {
        client->value.delete_object({
            object_handle, makrti::Binding<makrti::generated::Aircraft>::name, instance_name});
    });
}

makrti_result_t MAKRTI_C_CALL makrti_client_send_weapon_fire(
    makrti_client_t* client, const makrti_weapon_fire_t* value) {
    if (!client || !value) return invalid("WeaponFire arguments are null");
    return protect([&] { client->value.send(to_cpp(*value)); });
}

makrti_result_t MAKRTI_C_CALL makrti_client_subscribe_aircraft(
    makrti_client_t* client, makrti_aircraft_callback_t callback, void* context,
    makrti_subscription_t** subscription) {
    if (!client || !callback || !subscription) return invalid("Aircraft subscription arguments are null");
    *subscription = nullptr;
    return protect([&] {
        auto native = client->value.subscribe_object_events<makrti::generated::Aircraft>(
            [callback, context](makrti::ObjectEvent event, makrti::ObjectHandle handle,
                                const std::string& instance,
                                std::optional<makrti::generated::Aircraft> value) {
                makrti_aircraft_t converted{};
                const makrti_aircraft_t* pointer = nullptr;
                if (value) {
                    converted = {value->entity_id,
                                 value->position.x,
                                 value->position.y,
                                 value->position.z,
                                 value->callsign.c_str(),
                                 static_cast<int32_t>(value->status)};
                    pointer = &converted;
                }
                callback(context, to_c(event), handle, instance.c_str(), pointer);
            });
        *subscription = new makrti_subscription_t(std::move(native));
    });
}

makrti_result_t MAKRTI_C_CALL makrti_client_subscribe_weapon_fire(
    makrti_client_t* client, makrti_weapon_fire_callback_t callback, void* context,
    makrti_subscription_t** subscription) {
    if (!client || !callback || !subscription) return invalid("WeaponFire subscription arguments are null");
    *subscription = nullptr;
    return protect([&] {
        auto native = client->value.subscribe_interactions<makrti::generated::WeaponFire>(
            [callback, context](const makrti::generated::WeaponFire& value) {
                const makrti_weapon_fire_t converted{
                    value.shooter_id, value.target_id, value.event_id, value.weapon_type.c_str()};
                callback(context, &converted);
            });
        *subscription = new makrti_subscription_t(std::move(native));
    });
}

void MAKRTI_C_CALL makrti_subscription_destroy(makrti_subscription_t* subscription) {
    delete subscription;
}

} // extern "C"
