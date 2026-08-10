#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

#include <makrti/binding.hpp>
#include <makrti/configuration.hpp>
#include <makrti/export.hpp>

namespace makrti {

using ObjectHandle = std::uint64_t;
using SubscriptionId = std::uint64_t;
enum class ObjectEvent { Discovered, Updated, Removed };
using ObjectCallback = std::function<void(ObjectEvent, ObjectHandle, const std::string&, const RawValues&)>;
using InteractionCallback = std::function<void(const RawValues&)>;

class MAKRTI_API ITransport {
public:
    virtual ~ITransport() = default;
    virtual void connect(const Configuration& configuration) = 0;
    virtual void disconnect() noexcept = 0;
    [[nodiscard]] virtual bool connected() const noexcept = 0;
    virtual ObjectHandle register_object(const std::string& class_name,
                                         const std::string& instance_name) = 0;
    virtual void delete_object(ObjectHandle handle) = 0;
    virtual void update_object(ObjectHandle handle, const std::string& class_name,
                               const RawValues& values) = 0;
    virtual void send_interaction(const std::string& class_name,
                                  const RawValues& values) = 0;
    virtual SubscriptionId subscribe_object(const std::string& class_name,
                                             ObjectCallback callback) = 0;
    virtual SubscriptionId subscribe_interaction(const std::string& class_name,
                                                  InteractionCallback callback) = 0;
    virtual void unsubscribe(SubscriptionId id) noexcept = 0;
};

MAKRTI_API std::shared_ptr<ITransport> make_mock_transport();

} // namespace makrti
