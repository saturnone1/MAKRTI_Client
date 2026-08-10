#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <makrti/binding.hpp>
#include <makrti/export.hpp>

namespace makrti::encoding {

class MAKRTI_API Encoder final {
public:
    void write_i16_be(std::int16_t value);
    void write_i16_le(std::int16_t value);
    void write_i32_be(std::int32_t value);
    void write_i32_le(std::int32_t value);
    void write_i64_be(std::int64_t value);
    void write_i64_le(std::int64_t value);
    void write_u32_be(std::uint32_t value);
    void write_f32_be(float value);
    void write_f32_le(float value);
    void write_f64_be(double value);
    void write_f64_le(double value);
    void write_octet(std::byte value);
    void write_bool(bool value);
    void write_ascii_char(char value);
    void write_unicode_char(char16_t value);
    void write_ascii_string(const std::string& value);
    void write_unicode_string(const std::u16string& value);
    void write_opaque(const Bytes& value);
    void align_to(std::size_t alignment);
    Bytes take();

private:
    Bytes bytes_;
};

class MAKRTI_API Decoder final {
public:
    explicit Decoder(const Bytes& bytes) : bytes_(bytes) {}
    Decoder(Bytes&&) = delete;

    std::int16_t read_i16_be();
    std::int16_t read_i16_le();
    std::int32_t read_i32_be();
    std::int32_t read_i32_le();
    std::int64_t read_i64_be();
    std::int64_t read_i64_le();
    std::uint32_t read_u32_be();
    float read_f32_be();
    float read_f32_le();
    double read_f64_be();
    double read_f64_le();
    std::byte read_octet();
    bool read_bool();
    char read_ascii_char();
    char16_t read_unicode_char();
    std::string read_ascii_string();
    std::u16string read_unicode_string();
    Bytes read_opaque();
    void align_to(std::size_t alignment);
    void require_end() const;

private:
    void require(std::size_t count) const;
    const Bytes& bytes_;
    std::size_t offset_{};
};

} // namespace makrti::encoding
