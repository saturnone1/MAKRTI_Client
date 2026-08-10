#include <makrti/client.hpp>

#include <utility>

#include <makrti/errors.hpp>

namespace makrti {

Client::Client(Configuration configuration, std::shared_ptr<ITransport> transport)
    : configuration_(std::move(configuration)), transport_(std::move(transport)) {
    if (!transport_) throw TransportError("A transport implementation is required");
    validate_configuration(configuration_);
}

Client::~Client() { disconnect(); }

void Client::connect() {
    if (connected()) throw TransportError("Client is already connected");
    transport_->connect(configuration_);
}

void Client::disconnect() noexcept { transport_->disconnect(); }

bool Client::connected() const noexcept { return transport_->connected(); }

void Client::delete_object(const ObjectInstance& object) {
    transport_->delete_object(object.handle);
}

} // namespace makrti
