#pragma once

#include <stddef.h>
#include <stdint.h>

#if defined(_WIN32)
#  define MAKRTI_C_CALL __cdecl
#  if defined(MAKRTI_C_BUILDING_LIBRARY)
#    define MAKRTI_C_API __declspec(dllexport)
#  else
#    define MAKRTI_C_API __declspec(dllimport)
#  endif
#elif defined(__GNUC__)
#  define MAKRTI_C_CALL
#  define MAKRTI_C_API __attribute__((visibility("default")))
#else
#  define MAKRTI_C_CALL
#  define MAKRTI_C_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef struct makrti_client_t makrti_client_t;
typedef struct makrti_subscription_t makrti_subscription_t;

typedef enum makrti_result_t {
    MAKRTI_OK = 0,
    MAKRTI_INVALID_ARGUMENT = 1,
    MAKRTI_CONFIGURATION_ERROR = 2,
    MAKRTI_CONTRACT_ERROR = 3,
    MAKRTI_TRANSPORT_ERROR = 4,
    MAKRTI_ENCODING_ERROR = 5,
    MAKRTI_INTERNAL_ERROR = 100
} makrti_result_t;

typedef enum makrti_object_event_t {
    MAKRTI_OBJECT_DISCOVERED = 0,
    MAKRTI_OBJECT_UPDATED = 1,
    MAKRTI_OBJECT_REMOVED = 2
} makrti_object_event_t;

typedef enum makrti_entity_status_t {
    MAKRTI_ENTITY_UNKNOWN = 0,
    MAKRTI_ENTITY_ACTIVE = 1,
    MAKRTI_ENTITY_DAMAGED = 2,
    MAKRTI_ENTITY_DESTROYED = 3
} makrti_entity_status_t;

typedef struct makrti_aircraft_t {
    int32_t entity_id;
    double position_x;
    double position_y;
    double position_z;
    const char* callsign;
    int32_t status;
} makrti_aircraft_t;

typedef struct makrti_weapon_fire_t {
    int32_t shooter_id;
    int32_t target_id;
    int64_t event_id;
    const char* weapon_type;
} makrti_weapon_fire_t;

typedef void(MAKRTI_C_CALL* makrti_aircraft_callback_t)(
    void* context,
    makrti_object_event_t event,
    uint64_t object_handle,
    const char* instance_name,
    const makrti_aircraft_t* value);

typedef void(MAKRTI_C_CALL* makrti_weapon_fire_callback_t)(
    void* context,
    const makrti_weapon_fire_t* value);

MAKRTI_C_API const char* MAKRTI_C_CALL makrti_version(void);
MAKRTI_C_API const char* MAKRTI_C_CALL makrti_last_error_message(void);

MAKRTI_C_API makrti_result_t MAKRTI_C_CALL makrti_client_create_mock(
    const char* configuration_path, makrti_client_t** client);
MAKRTI_C_API void MAKRTI_C_CALL makrti_client_destroy(makrti_client_t* client);
MAKRTI_C_API makrti_result_t MAKRTI_C_CALL makrti_client_connect(makrti_client_t* client);
MAKRTI_C_API void MAKRTI_C_CALL makrti_client_disconnect(makrti_client_t* client);
MAKRTI_C_API int32_t MAKRTI_C_CALL makrti_client_is_connected(const makrti_client_t* client);

MAKRTI_C_API makrti_result_t MAKRTI_C_CALL makrti_client_register_aircraft(
    makrti_client_t* client, const char* instance_name, uint64_t* object_handle);
MAKRTI_C_API makrti_result_t MAKRTI_C_CALL makrti_client_update_aircraft(
    makrti_client_t* client, uint64_t object_handle, const char* instance_name,
    const makrti_aircraft_t* value);
MAKRTI_C_API makrti_result_t MAKRTI_C_CALL makrti_client_delete_aircraft(
    makrti_client_t* client, uint64_t object_handle, const char* instance_name);
MAKRTI_C_API makrti_result_t MAKRTI_C_CALL makrti_client_send_weapon_fire(
    makrti_client_t* client, const makrti_weapon_fire_t* value);

MAKRTI_C_API makrti_result_t MAKRTI_C_CALL makrti_client_subscribe_aircraft(
    makrti_client_t* client, makrti_aircraft_callback_t callback, void* context,
    makrti_subscription_t** subscription);
MAKRTI_C_API makrti_result_t MAKRTI_C_CALL makrti_client_subscribe_weapon_fire(
    makrti_client_t* client, makrti_weapon_fire_callback_t callback, void* context,
    makrti_subscription_t** subscription);
MAKRTI_C_API void MAKRTI_C_CALL makrti_subscription_destroy(
    makrti_subscription_t* subscription);

#ifdef __cplusplus
}
#endif
