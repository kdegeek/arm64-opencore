// What recording a draw costs the CPU: CommandBuffer::draw timed on this machine, over the fake GPU. Only the encoding
// is timed (not the commit, which the fake interprets and the phone does not). The numbers are this machine's CPU, for
// comparing one build of the driver with another; they say nothing about what the GPU takes.
//
//   make bench-encode                  all the cases
//   out/host/encode-bench [DRAWS]      DRAWS per command buffer (default 1000)
//
// SPDX-License-Identifier: MIT
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "arcturus-engine/command.hpp"
#include "arcturus-engine/fake_gpu.hpp"
#include "arcturus-engine/render.hpp"
#include "arcturus-engine/texture.hpp"
#include "../validation/fixtures/tri_color_fs_air.hpp"
#include "../validation/fixtures/tri_color_vs_air.hpp"
#include "../validation/fixtures/tri_flat_fs_air.hpp"
#include "../validation/fixtures/tri_flat_vs_air.hpp"

using namespace arcturus::engine;
namespace kernels = arcturus::engine::kernels;

namespace {

constexpr int kRounds = 41;   // (odd: the median is one of them)

std::shared_ptr<Texture> target(Gpu& gpu, uint32_t w, uint32_t h) {
    TextureDesc d;
    d.format = PixelFormat::kRGBA8Unorm;
    d.width = w;
    d.height = h;
    d.usage = kTextureUsageRenderTarget | kTextureUsageRead;
    std::string why;
    auto t = Texture::make(gpu, d, &why);
    if (t == nullptr) {
        fprintf(stderr, "encode-bench: no texture: %s\n", why.c_str());
        exit(1);
    }
    return t;
}

Draw whole(uint32_t w, uint32_t h) {
    Draw d;
    d.vertexCount = 3;
    d.viewport = Viewport{0, 0, double(w), double(h), 0, 1};
    return d;
}

// the median nanoseconds of one draw over kRounds command buffers of DRAWS draws, the programs taken in turn
double timeDraws(CommandQueue& queue, const std::vector<Program>& programs, const RenderPass& pass, const Draw& draw, int draws) {
    std::vector<double> per;
    for (int round = 0; round < kRounds; round++) {
        auto cb = queue.commandBuffer();
        const auto begin = std::chrono::steady_clock::now();
        for (int i = 0; i < draws; i++) {
            if (!cb->draw(programs[size_t(i) % programs.size()], pass, draw, Bindings{}, Bindings{})) {
                fprintf(stderr, "encode-bench: a draw was refused: %s\n", cb->error().c_str());
                exit(1);
            }
        }
        const auto end = std::chrono::steady_clock::now();
        per.push_back(std::chrono::duration<double, std::nano>(end - begin).count() / draws);
        cb->commit();
        cb->waitUntilCompleted();
        if (cb->status() != CommandBuffer::kCompleted) {
            fprintf(stderr, "encode-bench: the buffer did not complete: %s\n", cb->error().c_str());
            exit(1);
        }
    }
    std::sort(per.begin(), per.end());
    return per[per.size() / 2];
}

}  // namespace

int main(int argc, char** argv) {
    const int draws = argc > 1 ? atoi(argv[1]) : 1000;
    if (draws <= 0) {
        fprintf(stderr, "usage: encode-bench [DRAWS]\n");
        return 2;
    }
    Gpu gpu(std::make_unique<FakeGpu>());
    std::string why;
    auto queue = CommandQueue::make(gpu, &why);
    if (queue == nullptr) {
        fprintf(stderr, "encode-bench: no queue: %s\n", why.c_str());
        return 1;
    }
    auto small = target(gpu, 64, 64), screen = target(gpu, 1080, 2400);
    RenderPass a, b;
    a.color0 = small.get();
    b.color0 = screen.get();
    const Program flat{kernels::tri_flat_vs_air, kernels::tri_flat_fs_air, Linkage{}, "tri_flat"};
    const Program color{kernels::tri_color_vs_air, kernels::tri_color_fs_air, Linkage{}, "tri_color"};
    printf("%d draws a command buffer, median of %d buffers, ns a draw:\n", draws, kRounds);
    printf("  one program, 64x64        %8.0f\n", timeDraws(*queue, {flat}, a, whole(64, 64), draws));
    printf("  two programs in turn      %8.0f\n", timeDraws(*queue, {flat, color}, a, whole(64, 64), draws));
    printf("  one program, 1080x2400    %8.0f\n", timeDraws(*queue, {flat}, b, whole(1080, 2400), draws));
    return 0;
}
