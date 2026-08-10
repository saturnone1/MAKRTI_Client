#include <iostream>
#include <string>

#include <makrti/makrti.hpp>

namespace {

void usage() {
    std::cout << "Usage:\n"
                 "  makrti-cli validate <config.xml>\n"
                 "  makrti-cli list\n"
                 "  makrti-cli demo <config.xml>\n";
}

} // namespace

int main(int argc, char** argv) {
    try {
        if (argc < 2) {
            usage();
            return 2;
        }
        const std::string command = argv[1];
        if (command == "list") {
            std::cout << "Object      HLAobjectRoot.Aircraft\n"
                         "Interaction HLAinteractionRoot.WeaponFire\n";
            return 0;
        }
        if ((command == "validate" || command == "demo") && argc == 3) {
            auto configuration = makrti::load_configuration(argv[2]);
            std::cout << "Configuration valid\n"
                      << "  transport: " << makrti::to_string(configuration.transport) << '\n'
                      << "  federation: " << configuration.federation_name << '\n'
                      << "  federate: " << configuration.federate_name << '\n';
            if (command == "validate") return 0;
            if (configuration.transport != makrti::TransportKind::Mock) {
                throw makrti::ConfigurationError("demo requires a Mock profile");
            }
            makrti::Client client(std::move(configuration), makrti::make_mock_transport());
            client.connect();
            auto subscription = client.subscribe_interactions<makrti::generated::WeaponFire>(
                [](const makrti::generated::WeaponFire& message) {
                    std::cout << "WeaponFire received: event=" << message.event_id
                              << ", weapon=" << message.weapon_type << '\n';
                });
            client.send(makrti::generated::WeaponFire{101, 202, 1, "TrainingMissile"});
            return 0;
        }
        usage();
        return 2;
    } catch (const std::exception& error) {
        std::cerr << "ERROR: " << error.what() << '\n';
        return 1;
    }
}
