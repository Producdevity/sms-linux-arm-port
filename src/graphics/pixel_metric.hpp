// GXReadPixMetric's clr_pixels_in, counted on the CPU because GLES 3 has no sample-count queries. Covers what
// the goop counters draw and reports other state as unsupported.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <unordered_map>

namespace sms::graphics {

struct MetricRegisters {
    const std::uint32_t* bp = nullptr;                   // 256 BP registers
    std::array<std::array<std::uint32_t, 8>, 2> tev{};   // [konst bank][0xE0..0xE7 - 0xE0], low 23 bits
    const std::uint32_t* xf = nullptr;                   // 0x1058 XF words: memory, then registers at 0x1000
};

struct MetricVertex {
    std::array<float, 3> position{};
    std::array<std::array<float, 2>, 8> texcoords{};
    // XF matrix row of the position (0) and of each texture coordinate (1..8).
    std::array<std::uint8_t, 9> matrix_rows{};
};

// An I8 image's texels in row order; generation changes whenever they do.
struct MetricTexture {
    const std::uint8_t* texels = nullptr;
    int width = 0, height = 0;
    std::uint64_t generation = 0;
};

class MetricTextures {
public:
    virtual ~MetricTextures() = default;
    // The texels of the I8 image at this GX address, or null when unknown.
    virtual const MetricTexture* texture(std::uint32_t address, int width, int height) = 0;
};

struct MetricCount {
    // 2x2 pixel blocks of each triangle with a pixel that passes the alpha test.
    std::uint64_t quads = 0;
    std::uint64_t triangles = 0;
    // The first state the model does not cover; the counts are then incomplete.
    const char* unsupported = nullptr;
};

// primitive: the opcode without its VAT bits.
unsigned primitive_triangles(std::uint8_t primitive, unsigned vertices);

using MetricTables = std::unordered_map<std::uint64_t, std::array<bool, 256>>;

class MetricDraw {
public:
    MetricDraw(const MetricRegisters& registers, MetricTextures& textures, MetricTables* tables = nullptr);
    ~MetricDraw();
    MetricDraw(const MetricDraw&) = delete;
    MetricDraw& operator=(const MetricDraw&) = delete;
    const char* unsupported() const;
    // Equal keys give equal counts.
    std::uint64_t key(const MetricVertex* vertices, std::size_t vertex_count, const std::uint16_t* indices,
                      std::size_t index_count) const;
    // Adds the triangles' (index triples) passing quads and their number to count.
    void count(const MetricVertex* vertices, std::size_t vertex_count, const std::uint16_t* indices,
               std::size_t index_count, MetricCount& count) const;

private:
    struct Plan;
    std::unique_ptr<Plan> plan_;
};

void count_triangles(const MetricRegisters& registers, const MetricVertex* vertices, std::size_t vertex_count,
                     const std::uint16_t* indices, std::size_t index_count, MetricTextures& textures,
                     MetricCount& count);

// GXReadPixMetric multiplies the counter by 4. Each triangle adds one quad, which the game subtracts.
inline std::uint32_t blend_input_pixels(const MetricCount& count) {
    return std::uint32_t((count.quads + count.triangles) * 4);
}

// Tiled I8 (8x4 texel blocks) to rows. width is a multiple of 8, height of 4.
void decode_i8(const std::uint8_t* tiled, int width, int height, std::uint8_t* rows);

}
