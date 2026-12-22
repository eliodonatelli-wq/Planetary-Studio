#include "planetary/ser_reader.hpp"

#include <algorithm>
#include <chrono>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {

using planetary::ser::ByteOrderConvention;
using planetary::ser::Reader;
using Bytes = std::vector<std::uint8_t>;

void require(bool condition, std::string_view message)
{
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

template<class Error, class Operation>
void rejects(Operation operation, std::string_view message)
{
    try {
        operation();
    } catch (const Error& error) {
        require(std::string_view(error.what()).find(message) != std::string_view::npos, error.what());
        return;
    }
    throw std::runtime_error("Expected rejection: " + std::string(message));
}

void put(Bytes& bytes, std::size_t offset, std::uint64_t value, unsigned count = 4)
{
    for (unsigned i = 0; i < count; ++i) {
        bytes.at(offset + i) = static_cast<std::uint8_t>(value >> (8 * i));
    }
}

constexpr std::uint64_t ticks = 638996580000000000ull;

Bytes header(unsigned color, unsigned flag, unsigned depth, unsigned frames = 2)
{
    Bytes bytes(178);
    const auto field = [&bytes](std::size_t offset, std::string_view value) {
        std::copy(value.begin(), value.end(), bytes.begin() + offset);
    };
    field(0, "LUCAM-RECORDER");
    field(42, "Observer");
    field(82, "1234567890123456789012345678901234567890");
    field(122, "Telescope");
    put(bytes, 14, 27);
    put(bytes, 18, color);
    put(bytes, 22, flag);
    put(bytes, 26, 2);
    put(bytes, 30, 1);
    put(bytes, 34, depth);
    put(bytes, 38, frames);
    put(bytes, 162, ticks + 36000000000ull, 8);
    put(bytes, 170, ticks, 8);
    return bytes;
}

struct Fixture {
    const std::filesystem::path path = std::filesystem::temp_directory_path() /
        ("planetary-ser-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));

    ~Fixture()
    {
        std::error_code error;
        std::filesystem::remove(path, error);
    }

    void write(const Bytes& bytes)
    {
        std::ofstream output(path, std::ios::binary);
        output.exceptions(std::ios::failbit | std::ios::badbit);
        output.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        output.close();
    }
};

void mono(Fixture& fixture)
{
    auto bytes = header(0, 0, 6);
    bytes.insert(bytes.end(), {0, 252, 16, 128});
    const auto trailer = bytes.size();
    bytes.resize(trailer + 16);
    put(bytes, trailer, ticks, 8);
    put(bytes, trailer + 8, ticks + 100000, 8);
    fixture.write(bytes);

    Reader reader(fixture.path);
    const auto& m = reader.metadata();
    require(m.camera_id == 27 && m.width == 2 && m.height == 1 && m.frame_count == 2 &&
            m.channels == 1 && m.bit_depth == 6 && m.frame_bytes == 2 &&
            m.color == planetary::ser::Color::mono && m.endian_flag == 0 &&
            m.source_little_endian && m.has_timestamps, "Mono header metadata");
    require(m.observer == "Observer" && m.instrument.size() == 40 && m.telescope == "Telescope",
            "Text metadata");
    require(m.utc_ticks == ticks && m.local_ticks == ticks + 36000000000ull, "Start times");
    Bytes frame(2);
    require(reader.timestamp(1) == ticks + 100000, "Last timestamp");
    reader.read_frame(0, frame);
    require(frame == Bytes{0, 252}, "MSB-aligned samples preserved");
    reader.read_frame(1, frame);
    require(frame == Bytes{16, 128}, "Sequential second frame");
    require(reader.timestamp(0) == ticks, "First timestamp");
    rejects<std::out_of_range>([&] { reader.read_frame(2, frame); }, "outside recording");
    rejects<std::out_of_range>([&] { reader.timestamp(2); }, "outside recording");
    rejects<std::invalid_argument>([&] { reader.read_frame(0, {}); }, "match frame size");
}

void colors(Fixture& fixture)
{
    for (const unsigned color : {8, 9, 10, 11, 16, 17, 18, 19}) {
        auto bytes = header(color, 0, 12, 1);
        bytes.insert(bytes.end(), {0x34, 0x02, 0xff, 0x0f});
        fixture.write(bytes);
        Reader reader(fixture.path);
        Bytes frame(4);
        reader.read_frame(0, frame);
        require(static_cast<unsigned>(reader.metadata().color) == color &&
                reader.metadata().channels == 1 && reader.metadata().bit_depth == 12 &&
                frame == Bytes{0x34, 0x02, 0xff, 0x0f} && !reader.timestamp(0),
                "Raw Bayer samples and pattern");
    }
    auto rgb = header(100, 0, 8, 1);
    rgb.insert(rgb.end(), {10, 20, 30, 40, 50, 60});
    fixture.write(rgb);
    {
        Reader reader(fixture.path);
        Bytes frame(6);
        reader.read_frame(0, frame);
        require(reader.metadata().color == planetary::ser::Color::rgb &&
                frame == Bytes{10, 20, 30, 40, 50, 60}, "RGB order");
    }
    for (const unsigned flag : {0, 1}) {
        auto bgr = header(101, flag, 16, 1);
        bgr.insert(bgr.end(), {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12});
        fixture.write(bgr);
        const auto convention = flag == 0 ? ByteOrderConvention::specification :
                                            ByteOrderConvention::capture_software;
        Reader reader(fixture.path, convention);
        Bytes frame(12);
        reader.read_frame(0, frame);
        require(reader.metadata().color == planetary::ser::Color::bgr &&
                reader.metadata().channels == 3 && !reader.metadata().source_little_endian &&
                frame == Bytes{2, 1, 4, 3, 6, 5, 8, 7, 10, 9, 12, 11},
                "BGR order and big-endian conversion");
    }
}

void malformed(Fixture& fixture)
{
    const auto invalid = [&fixture](const Bytes& bytes, std::string_view message) {
        fixture.write(bytes);
        rejects<std::runtime_error>([&] { Reader reader(fixture.path); }, message);
    };
    invalid(Bytes(177), "Incomplete SER header");
    auto bytes = header(0, 0, 8, 1);
    bytes.push_back(0);
    invalid(bytes, "Truncated SER frame data");
    bytes.insert(bytes.end(), {0, 0});
    invalid(bytes, "Invalid SER timestamp trailer length");
    bytes.pop_back();
    const auto invalid_field = [&](std::size_t offset, unsigned value, std::string_view message) {
        auto changed = bytes;
        put(changed, offset, value);
        invalid(changed, message);
    };
    invalid_field(0, 1, "Invalid SER file signature");
    invalid_field(18, 99, "Unsupported SER ColorID");
    invalid_field(22, 2, "Invalid SER byte order flag");
    invalid_field(26, 0, "Invalid SER dimensions");
    invalid_field(34, 17, "Invalid SER dimensions");
    invalid_field(38, 0, "Invalid SER dimensions");

    auto overflow = header(100, 0, 16, 1);
    put(overflow, 26, std::numeric_limits<std::uint32_t>::max());
    put(overflow, 30, std::numeric_limits<std::uint32_t>::max());
    invalid(overflow, "SER size exceeds supported range");
}

} // namespace

int main()
{
    try {
        Fixture fixture;
        mono(fixture);
        colors(fixture);
        malformed(fixture);
        std::cout << "SER metadata, samples, timestamps, access and malformed fixtures passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
