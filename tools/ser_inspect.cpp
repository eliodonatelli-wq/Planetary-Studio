#include "planetary/ser_reader.hpp"

#include <chrono>
#include <iomanip>
#include <iostream>
#include <string_view>
#include <vector>

int main(int argc, char** argv)
{
    if (argc < 2 || argc > 3 || (argc == 3 && std::string_view(argv[2]) != "--verify")) {
        std::cerr << "Usage: ser_inspect FILE [--verify]\n";
        return 2;
    }
    try {
        constexpr std::uint64_t max_buffer = 256ull * 1024 * 1024;
        planetary::ser::Reader reader(argv[1]);
        const auto& m = reader.metadata();
        if (m.frame_bytes > max_buffer) {
            throw std::runtime_error("Frame exceeds the diagnostic tool's 256 MiB buffer limit");
        }
        std::vector<std::uint8_t> frame(static_cast<std::size_t>(m.frame_bytes));
        std::uint64_t hash = 14695981039346656037ull;
        const auto start = std::chrono::steady_clock::now();
        for (std::uint32_t i = 0; i < m.frame_count; ++i) {
            reader.read_frame(i, frame);
            if (argc == 3) {
                for (const auto sample_byte : frame) {
                    hash = (hash ^ sample_byte) * 1099511628211ull;
                }
            }
        }
        const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - start;
        std::cout << m.width << 'x' << m.height << ", " << m.frame_count << " frames, "
                  << m.bit_depth << " bits, ColorID " << static_cast<unsigned>(m.color)
                  << ", endian flag " << m.endian_flag << ", frame buffer " << m.frame_bytes
                  << " bytes\n";
        std::cout << "Observer: " << m.observer << ", camera: " << m.instrument
                  << ", telescope: " << m.telescope << '\n'
                  << "Local/UTC start ticks: " << m.local_ticks << '/' << m.utc_ticks << '\n';
        if (m.has_timestamps) {
            std::cout << "First/last frame ticks: " << *reader.timestamp(0) << '/'
                      << *reader.timestamp(m.frame_count - 1) << '\n';
        }
        const double mib = static_cast<double>(m.frame_bytes * m.frame_count) / (1024 * 1024);
        std::cout << std::fixed << std::setprecision(6) << elapsed.count() << " s, "
                  << mib / elapsed.count() << " MiB/s\n";
        if (argc == 3) {
            std::cout << "Frame bytes FNV-1a: " << std::hex << hash << '\n';
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
