#include <makrti/transport.hpp>

#include <mutex>
#include <unordered_map>
#include <utility>
#include <vector>

#include <makrti/errors.hpp>

namespace makrti {
namespace {

class MockTransport final : public ITransport {
public:
    void connect(const Configuration&) override {
        std::lock_guard<std::mutex> lock(mutex_);
        if (connected_) throw TransportError("Mock transport is already connected");
        connected_ = true;
    }

    void disconnect() noexcept override {
        std::lock_guard<std::mutex> lock(mutex_);
        connected_ = false;
        objects_.clear();
        object_subscribers_.clear();
        interaction_subscribers_.clear();
    }

    [[nodiscard]] bool connected() const noexcept override {
        std::lock_guard<std::mutex> lock(mutex_);
        return connected_;
    }

    ObjectHandle register_object(const std::string& class_name,
                                 const std::string& instance_name) override {
        std::vector<ObjectCallback> callbacks;
        ObjectHandle handle{};
        {
            std::lock_guard<std::mutex> lock(mutex_);
            require_connected();
            handle = next_object_++;
            objects_.emplace(handle, ObjectState{class_name, instance_name});
            for (const auto& entry : object_subscribers_) {
                if (entry.second.class_name == class_name) callbacks.push_back(entry.second.callback);
            }
        }
        for (auto& callback : callbacks) {
            callback(ObjectEvent::Discovered, handle, instance_name, {});
        }
        return handle;
    }

    void delete_object(ObjectHandle handle) override {
        std::vector<ObjectCallback> callbacks;
        std::string instance_name;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            require_connected();
            const auto object = objects_.find(handle);
            if (object == objects_.end()) throw TransportError("Unknown object handle");
            instance_name = object->second.instance_name;
            for (const auto& entry : object_subscribers_) {
                if (entry.second.class_name == object->second.class_name) callbacks.push_back(entry.second.callback);
            }
            objects_.erase(object);
        }
        for (auto& callback : callbacks) {
            callback(ObjectEvent::Removed, handle, instance_name, {});
        }
    }

    void update_object(ObjectHandle handle, const std::string& class_name,
                       const RawValues& values) override {
        std::vector<ObjectCallback> callbacks;
        std::string instance_name;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            require_connected();
            const auto object = objects_.find(handle);
            if (object == objects_.end()) throw TransportError("Unknown object handle");
            if (object->second.class_name != class_name) throw ContractError("Object class mismatch");
            instance_name = object->second.instance_name;
            for (const auto& entry : object_subscribers_) {
                if (entry.second.class_name == class_name) callbacks.push_back(entry.second.callback);
            }
        }
        for (auto& callback : callbacks) callback(ObjectEvent::Updated, handle, instance_name, values);
    }

    void send_interaction(const std::string& class_name,
                          const RawValues& values) override {
        std::vector<InteractionCallback> callbacks;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            require_connected();
            for (const auto& entry : interaction_subscribers_) {
                if (entry.second.class_name == class_name) callbacks.push_back(entry.second.callback);
            }
        }
        for (auto& callback : callbacks) callback(values);
    }

    SubscriptionId subscribe_object(const std::string& class_name,
                                    ObjectCallback callback) override {
        if (!callback) throw TransportError("Object callback is empty");
        SubscriptionId id{};
        std::vector<std::pair<ObjectHandle, std::string>> existing;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            require_connected();
            id = next_subscription_++;
            for (const auto& object : objects_) {
                if (object.second.class_name == class_name) {
                    existing.emplace_back(object.first, object.second.instance_name);
                }
            }
            object_subscribers_.emplace(id, ObjectSubscriber{class_name, callback});
        }
        for (const auto& object : existing) {
            callback(ObjectEvent::Discovered, object.first, object.second, {});
        }
        return id;
    }

    SubscriptionId subscribe_interaction(const std::string& class_name,
                                         InteractionCallback callback) override {
        std::lock_guard<std::mutex> lock(mutex_);
        require_connected();
        if (!callback) throw TransportError("Interaction callback is empty");
        const auto id = next_subscription_++;
        interaction_subscribers_.emplace(id, InteractionSubscriber{class_name, std::move(callback)});
        return id;
    }

    void unsubscribe(SubscriptionId id) noexcept override {
        std::lock_guard<std::mutex> lock(mutex_);
        object_subscribers_.erase(id);
        interaction_subscribers_.erase(id);
    }

private:
    struct ObjectState { std::string class_name; std::string instance_name; };
    struct ObjectSubscriber { std::string class_name; ObjectCallback callback; };
    struct InteractionSubscriber { std::string class_name; InteractionCallback callback; };

    void require_connected() const {
        if (!connected_) throw TransportError("Mock transport is not connected");
    }

    mutable std::mutex mutex_;
    bool connected_{};
    ObjectHandle next_object_{1};
    SubscriptionId next_subscription_{1};
    std::unordered_map<ObjectHandle, ObjectState> objects_;
    std::unordered_map<SubscriptionId, ObjectSubscriber> object_subscribers_;
    std::unordered_map<SubscriptionId, InteractionSubscriber> interaction_subscribers_;
};

} // namespace

std::shared_ptr<ITransport> make_mock_transport() {
    return std::make_shared<MockTransport>();
}

} // namespace makrti
