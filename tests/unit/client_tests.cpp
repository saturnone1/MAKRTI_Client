#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include <makrti/makrti.hpp>

namespace {

void expect(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
}

template <typename Exception, typename Callback>
void expect_throws(Callback&& callback, const std::string& message) {
    try {
        callback();
    } catch (const Exception&) {
        return;
    }
    throw std::runtime_error(message);
}

makrti::Configuration mock_configuration() {
    return makrti::load_configuration(
        std::filesystem::path(MAKRTI_SOURCE_DIR) / "config" / "makrti_client.mock.xml");
}

void test_generated_codec_round_trip() {
    const makrti::generated::Aircraft input{42, {1.25, -2.5, 3000.0}, "EAGLE-1",
                                             makrti::generated::EntityStatus::Active};
    const auto output = makrti::Binding<makrti::generated::Aircraft>::decode(
        makrti::Binding<makrti::generated::Aircraft>::encode(input));
    expect(output.entity_id == input.entity_id, "entity id round-trip failed");
    expect(std::abs(output.position.x - input.position.x) < 1e-12, "position x failed");
    expect(std::abs(output.position.y - input.position.y) < 1e-12, "position y failed");
    expect(std::abs(output.position.z - input.position.z) < 1e-12, "position z failed");
    expect(output.callsign == input.callsign, "callsign round-trip failed");
    expect(output.status == input.status, "status round-trip failed");
}

void test_mock_object_and_interaction() {
    makrti::Client client(mock_configuration(), makrti::make_mock_transport());
    client.connect();
    int object_count = 0;
    int discovered_count = 0;
    int removed_count = 0;
    int interaction_count = 0;
    auto objects = client.subscribe_object_updates<makrti::generated::Aircraft>(
        [&](makrti::ObjectHandle, const std::string& name,
            const makrti::generated::Aircraft& aircraft) {
            ++object_count;
            expect(name == "Aircraft-42", "instance name mismatch");
            expect(aircraft.entity_id == 42, "reflected object mismatch");
        });
    auto lifecycle = client.subscribe_object_events<makrti::generated::Aircraft>(
        [&](makrti::ObjectEvent event, makrti::ObjectHandle, const std::string&,
            std::optional<makrti::generated::Aircraft> value) {
            if (event == makrti::ObjectEvent::Discovered) ++discovered_count;
            if (event == makrti::ObjectEvent::Removed) ++removed_count;
            if (event == makrti::ObjectEvent::Updated) expect(value.has_value(), "update has no value");
        });
    auto interactions = client.subscribe_interactions<makrti::generated::WeaponFire>(
        [&](const makrti::generated::WeaponFire& fire) {
            ++interaction_count;
            expect(fire.event_id == 7, "interaction event mismatch");
        });

    const auto object = client.register_object<makrti::generated::Aircraft>("Aircraft-42");
    expect(discovered_count == 1, "object discovery callback count mismatch");
    client.update(object, makrti::generated::Aircraft{
                              42, {1, 2, 3}, "EAGLE-1",
                              makrti::generated::EntityStatus::Active});
    client.send(makrti::generated::WeaponFire{42, 99, 7, "TrainingMissile"});
    expect(object_count == 1, "object callback count mismatch");
    expect(interaction_count == 1, "interaction callback count mismatch");

    interactions.reset();
    client.send(makrti::generated::WeaponFire{42, 99, 8, "TrainingMissile"});
    expect(interaction_count == 1, "cancelled subscription received a callback");
    client.delete_object(object);
    expect(removed_count == 1, "object removal callback count mismatch");
}

void test_errors_are_explicit() {
    const makrti::Bytes truncated{std::byte{0}, std::byte{1}};
    makrti::encoding::Decoder decoder(truncated);
    expect_throws<makrti::EncodingError>([&] { decoder.read_i32_be(); },
                                         "truncated value was accepted");
    auto transport = makrti::make_mock_transport();
    expect_throws<makrti::TransportError>(
        [&] { transport->send_interaction("HLAinteractionRoot.WeaponFire", {}); },
        "disconnected transport accepted a send");
}

void test_ieee_encoding_boundaries() {
    makrti::encoding::Encoder record;
    record.write_octet(std::byte{0x7f});
    record.write_i32_be(0x01020304);
    const auto bytes = record.take();
    expect(bytes.size() == 8, "32-bit field was not aligned to a 4-octet boundary");
    expect(bytes[1] == std::byte{0} && bytes[2] == std::byte{0} && bytes[3] == std::byte{0},
           "alignment padding is not zero");
    expect(bytes[4] == std::byte{1} && bytes[7] == std::byte{4}, "big-endian encoding failed");

    makrti::encoding::Encoder text;
    text.write_ascii_string("A");
    const auto encoded_text = text.take();
    expect(encoded_text.size() == 5, "HLAASCIIstring contains non-standard trailing padding");
}

void test_configuration_rejects_unknown_element() {
    const auto profile = std::filesystem::temp_directory_path() / "makrti-invalid-profile.xml";
    {
        std::ofstream output(profile);
        output << "<makrti_client><federaton_name>typo</federaton_name></makrti_client>";
    }
    expect_throws<makrti::ConfigurationError>(
        [&] { static_cast<void>(makrti::load_configuration(profile)); },
        "unknown configuration element was accepted");
    std::error_code ignored;
    std::filesystem::remove(profile, ignored);
}

} // namespace

int main() {
    const std::vector<std::pair<std::string, std::function<void()>>> tests{
        {"generated codec round-trip", test_generated_codec_round_trip},
        {"mock object and interaction", test_mock_object_and_interaction},
        {"explicit errors", test_errors_are_explicit},
        {"IEEE encoding boundaries", test_ieee_encoding_boundaries},
        {"configuration typo rejection", test_configuration_rejects_unknown_element},
    };
    int failures = 0;
    for (const auto& test : tests) {
        try {
            test.second();
            std::cout << "[PASS] " << test.first << '\n';
        } catch (const std::exception& error) {
            ++failures;
            std::cerr << "[FAIL] " << test.first << ": " << error.what() << '\n';
        }
    }
    return failures == 0 ? 0 : 1;
}
