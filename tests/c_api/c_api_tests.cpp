#include <makrti/c_api.h>

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

void expect(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void check(makrti_result_t result) {
    if (result != MAKRTI_OK) throw std::runtime_error(makrti_last_error_message());
}

struct Observations {
    int discovered{};
    int updated{};
    int removed{};
    int interactions{};
};

void MAKRTI_C_CALL on_aircraft(void* context, makrti_object_event_t event, uint64_t,
                               const char* instance, const makrti_aircraft_t* value) {
    auto& seen = *static_cast<Observations*>(context);
    expect(std::string(instance) == "C-Aircraft", "C callback instance mismatch");
    if (event == MAKRTI_OBJECT_DISCOVERED) ++seen.discovered;
    if (event == MAKRTI_OBJECT_UPDATED) {
        ++seen.updated;
        expect(value && value->entity_id == 17, "C callback aircraft mismatch");
        expect(std::string(value->callsign) == "VIPER-17", "C callback string mismatch");
    }
    if (event == MAKRTI_OBJECT_REMOVED) ++seen.removed;
}

void MAKRTI_C_CALL on_weapon_fire(void* context, const makrti_weapon_fire_t* value) {
    auto& seen = *static_cast<Observations*>(context);
    ++seen.interactions;
    expect(value && value->event_id == 99, "C callback interaction mismatch");
}

} // namespace

int main() {
    try {
        const auto profile = std::filesystem::path(MAKRTI_SOURCE_DIR) / "config" /
                             "makrti_client.mock.xml";
        makrti_client_t* client = nullptr;
        check(makrti_client_create_mock(profile.string().c_str(), &client));
        expect(client != nullptr, "C client was not created");
        check(makrti_client_connect(client));
        expect(makrti_client_is_connected(client) == 1, "C client did not connect");

        Observations seen;
        makrti_subscription_t* aircraft_subscription = nullptr;
        makrti_subscription_t* interaction_subscription = nullptr;
        check(makrti_client_subscribe_aircraft(client, on_aircraft, &seen,
                                               &aircraft_subscription));
        check(makrti_client_subscribe_weapon_fire(client, on_weapon_fire, &seen,
                                                  &interaction_subscription));

        uint64_t handle = 0;
        check(makrti_client_register_aircraft(client, "C-Aircraft", &handle));
        const makrti_aircraft_t aircraft{17, 1.0, 2.0, 3.0, "VIPER-17", MAKRTI_ENTITY_ACTIVE};
        check(makrti_client_update_aircraft(client, handle, "C-Aircraft", &aircraft));
        const makrti_weapon_fire_t fire{17, 18, 99, "TrainingMissile"};
        check(makrti_client_send_weapon_fire(client, &fire));
        check(makrti_client_delete_aircraft(client, handle, "C-Aircraft"));

        expect(seen.discovered == 1 && seen.updated == 1 && seen.removed == 1,
               "C object lifecycle counts mismatch");
        expect(seen.interactions == 1, "C interaction count mismatch");

        makrti_subscription_destroy(interaction_subscription);
        makrti_subscription_destroy(aircraft_subscription);
        makrti_client_disconnect(client);
        makrti_client_destroy(client);

        client = nullptr;
        const auto error = makrti_client_create_mock("missing-profile.xml", &client);
        expect(error == MAKRTI_CONFIGURATION_ERROR && client == nullptr,
               "C API error mapping failed");
        expect(std::string(makrti_last_error_message()).find("Cannot open") != std::string::npos,
               "C API error message is missing");
        std::cout << "[PASS] C ABI lifecycle and error mapping\n";
        return EXIT_SUCCESS;
    } catch (const std::exception& error) {
        std::cerr << "[FAIL] " << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
