#include "planetary/ser_reader.hpp"

#include <algorithm>
#include <array>
#include <limits>
#include <stdexcept>
#include <string_view>

namespace planetary::ser {
namespace {

constexpr std::uint64_t header_bytes = 178;

std::uint64_t little_endian(std::span<const std::uint8_t> bytes)
{
    std::uint64_t value = 0;
    for (auto it = bytes.rbegin(); it != bytes.rend(); ++it) {
        value = (value << 8) | *it;
    }
    return value;
}

std::uint64_t multiply(std::uint64_t a, std::uint64_t b)
{
    if (b != 0 && a > std::numeric_limits<std::uint64_t>::max() / b) {
        throw std::runtime_error("SER size exceeds supported range");
    }
    return a * b;
}

std::uint32_t channel_count(Color color)
{
    switch (color) {
    case Color::mono:
    case Color::rggb:
    case Color::grbg:
    case Color::gbrg:
    case Color::bggr:
    case Color::cyym:
    case Color::ycmy:
    case Color::ymcy:
    case Color::myyc:
        return 1;
    case Color::rgb:
    case Color::bgr:
        return 3;
    }
    throw std::runtime_error("Unsupported SER ColorID");
}

std::string header_string(std::span<const std::uint8_t> field)
{
    return {field.begin(), std::find(field.begin(), field.end(), 0)};
}

} // namespace

Reader::Reader(const std::filesystem::path& path, ByteOrderConvention convention)
    : input_(path, std::ios::binary | std::ios::ate)
{
    if (!input_) {
        throw std::runtime_error("Cannot open SER file");
    }

    const auto length = input_.tellg();
    if (length < static_cast<std::streamoff>(header_bytes)) {
        throw std::runtime_error("Incomplete SER header");
    }
    const auto file_bytes = static_cast<std::uint64_t>(length);

    std::array<std::uint8_t, header_bytes> header{};
    read_at(0, header);
    const std::span<const std::uint8_t> bytes(header);
    constexpr std::string_view magic = "LUCAM-RECORDER";
    if (!std::equal(magic.begin(), magic.end(), bytes.begin())) {
        throw std::runtime_error("Invalid SER file signature");
    }
    const auto u32 = [bytes](std::size_t offset) {
        return static_cast<std::uint32_t>(little_endian(bytes.subspan(offset, 4)));
    };

    auto& m = metadata_;
    m.camera_id = u32(14);
    m.color = static_cast<Color>(u32(18));
    m.channels = channel_count(m.color);
    m.endian_flag = u32(22);
    if (m.endian_flag > 1) {
        throw std::runtime_error("Invalid SER byte order flag");
    }
    // Widely used recorders invert the flag described in the SER v3 specification.
    m.source_little_endian = m.endian_flag ==
        (convention == ByteOrderConvention::capture_software ? 0u : 1u);
    m.width = u32(26);
    m.height = u32(30);
    m.bit_depth = u32(34);
    m.frame_count = u32(38);
    if (m.width == 0 || m.height == 0 || m.bit_depth == 0 || m.bit_depth > 16 ||
        m.frame_count == 0) {
        throw std::runtime_error("Invalid SER dimensions, sample depth or frame count");
    }
    m.observer = header_string(bytes.subspan(42, 40));
    m.instrument = header_string(bytes.subspan(82, 40));
    m.telescope = header_string(bytes.subspan(122, 40));
    m.local_ticks = little_endian(bytes.subspan(162, 8));
    m.utc_ticks = little_endian(bytes.subspan(170, 8));

    const auto pixel_bytes = m.channels * (m.bit_depth <= 8 ? 1u : 2u);
    m.frame_bytes = multiply(multiply(m.width, m.height), pixel_bytes);
    if (m.frame_bytes > std::numeric_limits<std::size_t>::max() ||
        m.frame_bytes > static_cast<std::uint64_t>(std::numeric_limits<std::streamsize>::max())) {
        throw std::runtime_error("SER frame exceeds supported buffer size");
    }
    if (m.frame_bytes > (file_bytes - header_bytes) / m.frame_count) {
        throw std::runtime_error("Truncated SER frame data");
    }
    frames_end_ = header_bytes + m.frame_bytes * m.frame_count;
    const auto trailing_bytes = file_bytes - frames_end_;
    if (trailing_bytes != 0 && trailing_bytes != 8ull * m.frame_count) {
        throw std::runtime_error("Invalid SER timestamp trailer length");
    }
    m.has_timestamps = trailing_bytes != 0;
}

void Reader::read_at(std::uint64_t offset, std::span<std::uint8_t> destination)
{
    if (position_ != offset) {
        input_.clear();
        input_.seekg(static_cast<std::streamoff>(offset));
    }
    if (!input_.read(reinterpret_cast<char*>(destination.data()),
                     static_cast<std::streamsize>(destination.size()))) {
        position_.reset();
        throw std::runtime_error("Incomplete SER read");
    }
    position_ = offset + destination.size();
}

void Reader::check_index(std::uint32_t index) const
{
    if (index >= metadata_.frame_count) {
        throw std::out_of_range("SER frame index outside recording");
    }
}

void Reader::read_frame(std::uint32_t index, std::span<std::uint8_t> destination)
{
    check_index(index);
    if (destination.size() != metadata_.frame_bytes) {
        throw std::invalid_argument("SER destination must match frame size");
    }

    read_at(header_bytes + metadata_.frame_bytes * index, destination);
    if (metadata_.bit_depth > 8 && !metadata_.source_little_endian) {
        for (std::size_t i = 0; i < destination.size(); i += 2) {
            std::swap(destination[i], destination[i + 1]);
        }
    }
}

std::optional<std::uint64_t> Reader::timestamp(std::uint32_t index)
{
    check_index(index);
    if (!metadata_.has_timestamps) {
        return std::nullopt;
    }
    std::array<std::uint8_t, 8> bytes{};
    read_at(frames_end_ + 8ull * index, bytes);
    return little_endian(bytes);
}

} // namespace planetary::ser
