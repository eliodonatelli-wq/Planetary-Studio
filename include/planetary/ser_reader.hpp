#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <span>
#include <string>

namespace planetary::ser {

enum class Color : std::uint32_t {
    mono = 0, rggb = 8, grbg, gbrg, bggr, cyym = 16, ycmy, ymcy, myyc,
    rgb = 100, bgr
};

enum class ByteOrderConvention { capture_software, specification };

struct Metadata {
    std::uint32_t camera_id;
    Color color;
    std::uint32_t endian_flag;
    bool source_little_endian;
    std::uint32_t width;
    std::uint32_t height;
    std::uint32_t bit_depth;
    std::uint32_t frame_count;
    std::uint32_t channels;
    std::uint64_t frame_bytes;
    std::string observer;
    std::string instrument;
    std::string telescope;
    std::uint64_t local_ticks;
    std::uint64_t utc_ticks;
    bool has_timestamps;
};

// Use one reader per thread. The source file must remain unchanged while open.
class Reader {
public:
    explicit Reader(const std::filesystem::path& path,
                    ByteOrderConvention convention = ByteOrderConvention::capture_software);

    const Metadata& metadata() const noexcept { return metadata_; }
    // The caller owns and reuses exactly frame_bytes bytes. Samples retain their
    // original bit alignment and channel order, with 16-bit words in little endian.
    void read_frame(std::uint32_t index, std::span<std::uint8_t> destination);
    std::optional<std::uint64_t> timestamp(std::uint32_t index);

private:
    void read_at(std::uint64_t offset, std::span<std::uint8_t> destination);
    void check_index(std::uint32_t index) const;

    std::ifstream input_;
    Metadata metadata_{};
    std::uint64_t frames_end_{};
    std::optional<std::uint64_t> position_;
};

} // namespace planetary::ser
