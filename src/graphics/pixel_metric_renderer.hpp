// GXReadPixMetric for the goop counters (PollutionCount.cpp). Counts the draws between the clear and the next
// draw-sync token on the CPU and publishes the count before the token's interrupt. Nothing waits for the GPU,
// so counts trail the goop by a fraction of a second.
#pragma once

#include "starlet/gx_fifo/renderer.hpp"

#include <memory>

namespace sms::graphics {

class PixelMetricRenderer final : public starlet::gx_fifo::Renderer {
public:
    explicit PixelMetricRenderer(starlet::gx_fifo::Renderer& inner);
    ~PixelMetricRenderer() override;

    void draw(const starlet::gx::State& state, const starlet::gx::Draw& draw, starlet::gx::MemoryReader& memory) override;
    void wait_until_idle() override;
    void copy_display(const starlet::gx::DisplayCopy& copy, std::uint8_t* destination, std::size_t bytes) override;
    void copy_texture(const starlet::gx::TextureCopy& copy, std::uint8_t* destination, std::size_t bytes,
                      std::uint32_t address) override;
    std::uint32_t peek_depth(int x, int y) override;
    std::uint32_t peek_color(int x, int y) override;
    bool resident_in(const void* data, std::size_t bytes) const override;
    void before_dma_read(const void* data, std::size_t bytes) override;
    void before_dma_write(const void* data, std::size_t bytes) override;
    void write_back(std::uint32_t address, std::size_t bytes, bool on) override;
    std::uint64_t write_backs_issued() const override;
    bool land_write_backs(std::uint64_t through, bool wait) override;
    int snapshot_efb(const starlet::gx::EfbRegion& region) override;
    int snapshot_efb_exact(const starlet::gx::EfbRegion& region) override;
    bool snapshot_ready(int index) const override;
    void wait_snapshot(int index) override;
    bool peek_depth_snapshot(int index, int x, int y, std::uint32_t& value) const override;
    bool peek_color_snapshot(int index, int x, int y, std::uint32_t& value) const override;
    void select_snapshot(int index) override;
    void release_snapshot(int index) override;
    void retain_snapshot(int index) override;
    int request_depth_readback() override;
    bool depth_readback_value(int handle, int x, int y, std::uint32_t& value) const override;
    void wait_depth_readback(int handle) override;
    void release_depth_readback(int handle) override;
    void set_frame_ahead(bool ahead) override;
    bool present(const starlet::gx::FramebufferView& frame, int drawable_width, int drawable_height, bool black) override;
    std::vector<std::uint8_t> readback() override;
    void print_stats(const starlet::gx_fifo::GpuCounters& gpu) override;

private:
    struct Impl;
    starlet::gx_fifo::Renderer& inner_;
    std::unique_ptr<Impl> impl_;
};

}

extern "C" {
// GXClearPixMetric: returns the BP word to write (0x57 with a sequence number).
unsigned sunshine_pixel_metric_clear(void);
// GXReadPixMetric's clr_pixels_in, in a draw-sync callback.
unsigned sunshine_pixel_metric_read(void);
}
