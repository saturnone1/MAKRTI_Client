#pragma once

#include <memory>
#include <optional>
#include <string>
#include <utility>

#include <makrti/binding.hpp>
#include <makrti/configuration.hpp>
#include <makrti/export.hpp>
#include <makrti/object.hpp>
#include <makrti/subscription.hpp>
#include <makrti/transport.hpp>

namespace makrti {

class MAKRTI_API Client final {
public:
    Client(Configuration configuration, std::shared_ptr<ITransport> transport);
    ~Client();
    Client(const Client&) = delete;
    Client& operator=(const Client&) = delete;
    Client(Client&&) = delete;
    Client& operator=(Client&&) = delete;

    void connect();
    void disconnect() noexcept;
    [[nodiscard]] bool connected() const noexcept;
    [[nodiscard]] const Configuration& configuration() const noexcept { return configuration_; }

    template <typename T>
    ObjectInstance register_object(const std::string& instance_name) {
        static_assert(Binding<T>::kind == MessageKind::Object, "T must be an HLA object type");
        return {transport_->register_object(Binding<T>::name, instance_name),
                Binding<T>::name, instance_name};
    }

    void delete_object(const ObjectInstance& object);

    template <typename T>
    void update(const ObjectInstance& object, const T& value) {
        static_assert(Binding<T>::kind == MessageKind::Object, "T must be an HLA object type");
        if (object.class_name != Binding<T>::name) {
            throw ContractError("Object instance class does not match message binding");
        }
        transport_->update_object(object.handle, Binding<T>::name, Binding<T>::encode(value));
    }

    template <typename T>
    void send(const T& value) {
        static_assert(Binding<T>::kind == MessageKind::Interaction,
                      "T must be an HLA interaction type");
        transport_->send_interaction(Binding<T>::name, Binding<T>::encode(value));
    }

    template <typename T, typename Callback>
    Subscription subscribe_object_updates(Callback&& callback) {
        static_assert(Binding<T>::kind == MessageKind::Object, "T must be an HLA object type");
        auto weak = std::weak_ptr<ITransport>(transport_);
        const auto id = transport_->subscribe_object(
            Binding<T>::name,
            [handler = std::forward<Callback>(callback)](ObjectEvent event, ObjectHandle handle,
                                                         const std::string& instance,
                                                         const RawValues& values) mutable {
                if (event != ObjectEvent::Updated) return;
                handler(handle, instance, Binding<T>::decode(values));
            });
        return Subscription([weak, id] { if (auto transport = weak.lock()) transport->unsubscribe(id); });
    }

    template <typename T, typename Callback>
    Subscription subscribe_object_events(Callback&& callback) {
        static_assert(Binding<T>::kind == MessageKind::Object, "T must be an HLA object type");
        auto weak = std::weak_ptr<ITransport>(transport_);
        const auto id = transport_->subscribe_object(
            Binding<T>::name,
            [handler = std::forward<Callback>(callback)](ObjectEvent event, ObjectHandle handle,
                                                         const std::string& instance,
                                                         const RawValues& values) mutable {
                std::optional<T> decoded;
                if (event == ObjectEvent::Updated) decoded = Binding<T>::decode(values);
                handler(event, handle, instance, std::move(decoded));
            });
        return Subscription([weak, id] { if (auto transport = weak.lock()) transport->unsubscribe(id); });
    }

    template <typename T, typename Callback>
    Subscription subscribe_interactions(Callback&& callback) {
        static_assert(Binding<T>::kind == MessageKind::Interaction,
                      "T must be an HLA interaction type");
        auto weak = std::weak_ptr<ITransport>(transport_);
        const auto id = transport_->subscribe_interaction(
            Binding<T>::name, [handler = std::forward<Callback>(callback)](const RawValues& values) mutable {
                handler(Binding<T>::decode(values));
            });
        return Subscription([weak, id] { if (auto transport = weak.lock()) transport->unsubscribe(id); });
    }

private:
    Configuration configuration_;
    std::shared_ptr<ITransport> transport_;
};

} // namespace makrti
