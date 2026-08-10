#include <makrti/makrti.hpp>

int main() {
    const makrti::generated::WeaponFire value{1, 2, 3, "smoke"};
    const auto encoded = makrti::Binding<makrti::generated::WeaponFire>::encode(value);
    return encoded.size() == 4 ? 0 : 1;
}
