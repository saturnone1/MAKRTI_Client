#include <makrti/encoding.hpp>

#include <cstring>
#include <limits>
#include <type_traits>

#include <makrti/errors.hpp>

namespace {

template <typename UInt>
void append_big(makrti::Bytes& out, UInt value) {
    static_assert(std::is_unsigned<UInt>::value, "unsigned type required");
    for (std::size_t index = sizeof(UInt); index > 0; --index) {
        out.push_back(static_cast<std::byte>((value >> ((index - 1) * 8U)) & 0xffU));
    }
}

template <typename UInt>
void append_little(makrti::Bytes& out, UInt value) {
    static_assert(std::is_unsigned<UInt>::value, "unsigned type required");
    for (std::size_t index = 0; index < sizeof(UInt); ++index) {
        out.push_back(static_cast<std::byte>((value >> (index * 8U)) & 0xffU));
    }
}

template <typename UInt>
UInt read_big(const makrti::Bytes& bytes, std::size_t offset) {
    UInt value{};
    for (std::size_t index = 0; index < sizeof(UInt); ++index) {
        value = static_cast<UInt>((value << 8U) | std::to_integer<unsigned int>(bytes[offset + index]));
    }
    return value;
}

template <typename UInt>
UInt read_little(const makrti::Bytes& bytes, std::size_t offset) {
    UInt value{};
    for (std::size_t index = 0; index < sizeof(UInt); ++index) {
        value |= static_cast<UInt>(std::to_integer<unsigned int>(bytes[offset + index])) << (index * 8U);
    }
    return value;
}

template <typename To, typename From>
To copy_bits(From value) {
    static_assert(sizeof(To) == sizeof(From), "bit widths must match");
    To result{};
    std::memcpy(&result, &value, sizeof(result));
    return result;
}

} // namespace

namespace makrti::encoding {

void Encoder::write_i16_be(std::int16_t value) { align_to(2); append_big(bytes_, static_cast<std::uint16_t>(value)); }
void Encoder::write_i16_le(std::int16_t value) { align_to(2); append_little(bytes_, static_cast<std::uint16_t>(value)); }
void Encoder::write_i32_be(std::int32_t value) { align_to(4); append_big(bytes_, static_cast<std::uint32_t>(value)); }
void Encoder::write_i32_le(std::int32_t value) { align_to(4); append_little(bytes_, static_cast<std::uint32_t>(value)); }
void Encoder::write_i64_be(std::int64_t value) { align_to(8); append_big(bytes_, static_cast<std::uint64_t>(value)); }
void Encoder::write_i64_le(std::int64_t value) { align_to(8); append_little(bytes_, static_cast<std::uint64_t>(value)); }
void Encoder::write_u32_be(std::uint32_t value) { align_to(4); append_big(bytes_, value); }
void Encoder::write_f32_be(float value) { align_to(4); append_big(bytes_, copy_bits<std::uint32_t>(value)); }
void Encoder::write_f32_le(float value) { align_to(4); append_little(bytes_, copy_bits<std::uint32_t>(value)); }
void Encoder::write_f64_be(double value) { align_to(8); append_big(bytes_, copy_bits<std::uint64_t>(value)); }
void Encoder::write_f64_le(double value) { align_to(8); append_little(bytes_, copy_bits<std::uint64_t>(value)); }
void Encoder::write_octet(std::byte value) { bytes_.push_back(value); }
void Encoder::write_bool(bool value) { write_i32_be(value ? 1 : 0); }
void Encoder::write_ascii_char(char value) { bytes_.push_back(static_cast<std::byte>(value)); }
void Encoder::write_unicode_char(char16_t value) { align_to(2); append_big(bytes_, static_cast<std::uint16_t>(value)); }

void Encoder::write_ascii_string(const std::string& value) {
    if (value.size() > std::numeric_limits<std::uint32_t>::max()) {
        throw EncodingError("ASCII string is too large for HLA encoding");
    }
    write_u32_be(static_cast<std::uint32_t>(value.size()));
    for (const unsigned char character : value) bytes_.push_back(static_cast<std::byte>(character));
}

void Encoder::write_unicode_string(const std::u16string& value) {
    if (value.size() > std::numeric_limits<std::uint32_t>::max()) {
        throw EncodingError("Unicode string is too large for HLA encoding");
    }
    write_u32_be(static_cast<std::uint32_t>(value.size()));
    for (const char16_t character : value) write_unicode_char(character);
}

void Encoder::write_opaque(const Bytes& value) {
    if (value.size() > std::numeric_limits<std::uint32_t>::max()) {
        throw EncodingError("Opaque value is too large for HLA encoding");
    }
    write_u32_be(static_cast<std::uint32_t>(value.size()));
    bytes_.insert(bytes_.end(), value.begin(), value.end());
}

Bytes Encoder::take() { return std::move(bytes_); }

void Encoder::align_to(std::size_t alignment) {
    if (alignment == 0 || (alignment & (alignment - 1U)) != 0) {
        throw EncodingError("HLA alignment must be a non-zero power of two");
    }
    while (bytes_.size() % alignment != 0) bytes_.push_back(std::byte{0});
}

void Decoder::require(std::size_t count) const {
    if (count > bytes_.size() - offset_) throw EncodingError("Truncated HLA encoded value");
}

std::int16_t Decoder::read_i16_be() { align_to(2); require(2); auto value = read_big<std::uint16_t>(bytes_, offset_); offset_ += 2; return static_cast<std::int16_t>(value); }
std::int16_t Decoder::read_i16_le() { align_to(2); require(2); auto value = read_little<std::uint16_t>(bytes_, offset_); offset_ += 2; return static_cast<std::int16_t>(value); }
std::int32_t Decoder::read_i32_be() { align_to(4); require(4); auto value = read_big<std::uint32_t>(bytes_, offset_); offset_ += 4; return static_cast<std::int32_t>(value); }
std::int32_t Decoder::read_i32_le() { align_to(4); require(4); auto value = read_little<std::uint32_t>(bytes_, offset_); offset_ += 4; return static_cast<std::int32_t>(value); }
std::int64_t Decoder::read_i64_be() { align_to(8); require(8); auto value = read_big<std::uint64_t>(bytes_, offset_); offset_ += 8; return static_cast<std::int64_t>(value); }
std::int64_t Decoder::read_i64_le() { align_to(8); require(8); auto value = read_little<std::uint64_t>(bytes_, offset_); offset_ += 8; return static_cast<std::int64_t>(value); }
std::uint32_t Decoder::read_u32_be() { align_to(4); require(4); auto value = read_big<std::uint32_t>(bytes_, offset_); offset_ += 4; return value; }
float Decoder::read_f32_be() { return copy_bits<float>(read_u32_be()); }
float Decoder::read_f32_le() { align_to(4); require(4); auto value = read_little<std::uint32_t>(bytes_, offset_); offset_ += 4; return copy_bits<float>(value); }
double Decoder::read_f64_be() { align_to(8); require(8); auto value = read_big<std::uint64_t>(bytes_, offset_); offset_ += 8; return copy_bits<double>(value); }
double Decoder::read_f64_le() { align_to(8); require(8); auto value = read_little<std::uint64_t>(bytes_, offset_); offset_ += 8; return copy_bits<double>(value); }
std::byte Decoder::read_octet() { require(1); return bytes_[offset_++]; }
bool Decoder::read_bool() { const auto value = read_i32_be(); if (value != 0 && value != 1) throw EncodingError("Invalid HLA boolean"); return value == 1; }
char Decoder::read_ascii_char() { return static_cast<char>(std::to_integer<unsigned char>(read_octet())); }
char16_t Decoder::read_unicode_char() { align_to(2); require(2); auto value = read_big<std::uint16_t>(bytes_, offset_); offset_ += 2; return static_cast<char16_t>(value); }

std::string Decoder::read_ascii_string() {
    const auto size = read_u32_be();
    require(size);
    std::string value;
    value.reserve(size);
    for (std::uint32_t index = 0; index < size; ++index) value.push_back(read_ascii_char());
    return value;
}

std::u16string Decoder::read_unicode_string() {
    const auto size = read_u32_be();
    if (size > (bytes_.size() - offset_) / 2U) throw EncodingError("Truncated HLA Unicode string");
    std::u16string value;
    value.reserve(size);
    for (std::uint32_t index = 0; index < size; ++index) value.push_back(read_unicode_char());
    return value;
}

Bytes Decoder::read_opaque() {
    const auto size = read_u32_be();
    require(size);
    Bytes value(bytes_.begin() + static_cast<std::ptrdiff_t>(offset_),
                bytes_.begin() + static_cast<std::ptrdiff_t>(offset_ + size));
    offset_ += size;
    return value;
}

void Decoder::align_to(std::size_t alignment) {
    if (alignment == 0 || (alignment & (alignment - 1U)) != 0) {
        throw EncodingError("HLA alignment must be a non-zero power of two");
    }
    const auto padding = (alignment - (offset_ % alignment)) % alignment;
    require(padding);
    offset_ += padding;
}

void Decoder::require_end() const {
    if (offset_ != bytes_.size()) throw EncodingError("Trailing bytes in HLA encoded value");
}

} // namespace makrti::encoding
