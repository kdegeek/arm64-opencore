<p align="center">
  <img src="assets/logo-wide.png" alt="Arcturus Engine" width="420">
</p>

# Arcturus Engine

High-throughput userspace GPU execution engine, PM4 command stream compiler, and adaptive tile-memory scheduler targeting Qualcomm Adreno A6xx GPUs on **hakios**.

> **Which GPU.** What differs from chip to chip (GMEM size from the kernel, the CCU split, the bins' limits and
> granules, the instruction cache, the magic registers) is a `ChipProfile` (`include/arcturus-engine/chip.hpp`), read
> while a pass is recorded. `chip_table.hpp` has a row for every Adreno A6xx part of Mesa's device table (made from it by
> `tools/mk-chips.py`: numbers are read, not typed). Only the A635 (chip `0x06030500`, the Adreno 642L of redwood,
> SM7325) has run on a phone: the other rows are refused (`arcturus_engine_chip_known`; the phone draws in software)
> unless the boot argument `metal_chip_try=1` asks to try them. The registers themselves are `a6xx.hpp`'s, and the
> tests plan and record against every row; a generation whose registers differ (the A7xx, the Adreno 740) has `a7xx.hpp` (Mesa's registers, with where the moved ones went)
> and `pm4::retarget`, which puts a recording's registers at the A7xx's addresses, but not the emitters whose packets hold a register in their
> payload, the per-chip magic registers or the A7xx's own CP init (`chip.hpp` lists them), and nothing of it has run on an Adreno 740: `chip_table.hpp` has the A7xx parts' profiles (the Adreno 740 among them) so that the refusal names the generation, and `arcturus_engine_open` refuses them even with `metal_chip_try=1`.

Arcturus Engine translates high-level graphics and compute workloads directly into native Adreno PM4 Indirect Buffer streams, driving hardware submission via the kernel DRM/MSM transport (`iokit_transport.cpp` / `gpu.cpp`) without an intermediate Vulkan or OpenGL driver layer.

---

## Architecture Overview

```
  Application / CoreAnimation / UIKit Frame
                    │
        ┌───────────▼───────────┐
        │  ArcturusEngineCA.m   │  Platform plugin, surface & cache coordinator
        │  ArcturusEngine.m     │  Shader specialization & stage/fold persistence
        └───────────┬───────────┘
                    │ C ABI (arcturus_engine.h)
        ┌───────────▼───────────┐
        │   Command & Render    │  Adaptive GMEM vs sysmem planner, draw-state
        │ command.cpp/render.cpp│  groups, static state deduplication, UBWC 2D ops
        └───────────┬───────────┘
                    │ AIR → NIR → ir3
        ┌───────────▼───────────┐
        │  Compiler & Linker    │  In-process AIR/NIR frontend + Mesa ir3 backend
        │ compiler.cpp/link.cpp │  & persistent .stage / .kernel / -fold-.stage cache
        └───────────┬───────────┘
                    │ PM4 Type 4 / Type 7 streams
        ┌───────────▼───────────┐
        │   GPU / DRM Transport │  BO pooling (32 MB; kernel keeps 160 MB), fence
        │  gpu.cpp / pm4.cpp    │  waiter, GPU recovery & zero-trap telemetry
        └───────────────────────┘
```

---

## Key Capabilities

### 1. Adaptive GMEM Tile & Sysmem Scheduler (`render.cpp`, `command.cpp`)
- **Dual-Mode Pass Recording**: Records light/unknown passes efficiently without CPU overhead (`peakDraws` hysteresis + draw-tier classification `tier 0..3`) and automatically promotes bandwidth-heavy sysmem passes (`>= 2000 us`) via `CommandQueue::likeVerdict` once hardware completion telemetry confirms tile wins (`13–56` GMEM tiles vs DRAM blending).
- **Zero-Redundancy Draw-State Grouping (`appendGrouped`)**: Extracts static pipeline/pass register groups once per draw signature (`STATICS`), deduplicates unchanged per-draw register packets via a thread-local `Mirror` cache (`value + gen`), and emits compact `CP_SET_DRAW_STATE` packets across binned tiles.
- **Draw tables are not zeroed (`CommandBuffer::tablePiece`)**: they are slices of recycled write-combined slabs. Only the words the command processor waits on after a flush are zeroed (`render::kTableZeroedBytes`); every other word is whatever its writer leaves, so a writer writes all that will be read. `make test-poison` fills what is handed out with garbage first, and the tests have to pass so too.

### 2. In-Process Shader Compiler & Persistent Stage Cache (`compiler.cpp`, `link.cpp`, `ArcturusEngineCA.m`)
- Compiles Apple IR (`.metallib` / bitcode) through hakios's AIR-to-NIR frontend and Mesa's `ir3` backend (`tools/mesa/`), linking VS/FS varyings and register allocations natively (`render::link`).
- **Control-Byte Folding & Async Specialization**: Analyses constant-buffer control flow (`arcturus_engine_function_control_bytes`) to fold large uber-shaders (57k+ instruction words) down to compact specialized variants (~64–128 words) on dedicated `QOS_CLASS_USER_INITIATED` specialization queues with lock-free/mutex `_specFast[32]` lookup and `QOS_CLASS_USER_INTERACTIVE` window-server promotion.
- **Persistent `.stage`, `.kernel` & `-fold-.stage` Seed Cache**: Caches both graphics stages and compute kernels (`compileAir`) in memory and on disk by compiler generation and AIR/constant hash, so that what has been compiled once is loaded from disk the next time. Variants are still made while a frame is shown, on the specialization queues; there is no dialog in the plug-in that compiles ahead of use.

### 3. Memory, Surface & UBWC Management (`texture.cpp`, `gpu.cpp`, `ArcturusEngineCA.m`)
- **UBWC Compression (`fdl6_layout`)**: Compresses 2D render targets and sampled `RGBA8`/`BGRA8`/`RGBA16Float` textures via flag buffers and hardware 2D engine blits (`compress` / `freshen`).
- **BO & Surface Pooling**: Reuses freed GPU buffers (32 MB of them at most, `kMaxPoolCount = 256`, none over 16 MB), zeroed again unless the caller says it writes them whole; lets them all go under memory pressure; caches recently bound `IOSurface` mappings (`kRecentSurfaces = 16`), and deduplicates submission BO lists in `Gpu::submit`.
- **Memoryless Target Recycling**: a texture asked for as memoryless does get DRAM (the window server's colour attachments, 17.5 MB a frame); its memory is kept when the texture goes (`HM_MEMORYLESS_KEEP`, 96 MB at most) and handed out again uncleared, instead of being allocated and zeroed anew every frame. GMEM holds the tiles of a pass; it is not what backs such a texture.

### 4. Hardware Validation & Fake GPU Harness (`fake_gpu.hpp`, `tools/`)
- Includes a strict cycle-independent PM4 packet/state interpreter (`fake_gpu.cpp`) verifying every register write, `LOAD_STATE6` preload, texture/sampler descriptor, `RB_MRT`/`SP_FS` linkage, and GPU hang/reset fence semantics on host builds (`x86_64` / `arm64` macOS & Linux).
- `tools/check-a6xx.py` cross-checks 1,652 Adreno A6xx register/field constants directly against Mesa's XML register definitions.

---

## Memory and priority: the knobs, and what to measure

Buffers kept for reuse are wired memory that jetsam charges to nobody, so keeping more of them makes jetsam end more
programs. The limits are boot arguments, so that they can be compared on a phone:

| Argument | Default | What it bounds |
| --- | --- | --- |
| `metal_pool_mb=N` | 32 | the plug-in's own kept buffers, per program, 0 to 512 MB |
| `gpu_keep_count=N` | 48 | the kernel's kept buffers per program, 1 to 96 |
| `gpu_keep_mb=N` | 160 | ... and their bytes together |
| `gpu_keep_kb=N` | 256 | ... none smaller than this |
| `metal_qos=1` | off | raises the window server's threads that make command buffers to user interactive |

**None of these defaults, and not `metal_qos`, has been measured on a phone since they were set.** To compare two
settings, boot with each, use the phone the same way for the same time (unlock, page the home screen, open a dozen
apps, go back), and take:

```sh
sysctl kern.hakios.gpu_memory      # what each program holds: its buffers, the surfaces, what it keeps
```

with the number of `memorystatus` kills in the kernel log, and `metal_fps=sample`'s lines for the frame rate.
Raise a limit only if the kills do not go up.

---

## Repository Layout

| Path | Description |
|---|---|
| `assets/` | Project branding & banners (`banner.jpg`, `banner.svg`) |
| `include/arcturus-engine/` | Public C ABI (`arcturus_engine.h`) and internal C++ headers (`a6xx.hpp`, `chip.hpp`, `pm4.hpp`, `gpu.hpp`, `command.hpp`, `render.hpp`, `compute.hpp`, `texture.hpp`, `compiler.hpp`, `kernel.hpp`, `metallib.hpp`, `fake_gpu.hpp`) |
| `src/` | Core C++17 implementation (`render.cpp`, `command.cpp`, `compute.cpp`, `texture.cpp`, `compiler.cpp`, `link.cpp`, `metallib.cpp`, `pm4.cpp`, `gpu.cpp`, `iokit_transport.cpp`, `c_api.cpp`, `fake_gpu.cpp`) |
| `runtime/` | Apple OS compositor/graphics runtime layer (`ArcturusEngine.m`, `ArcturusEngineCA.m`, `ArcturusEngine.plist`) and runtime integration checks (`runtime/validation/`) |
| `validation/` | Host unit & regression validation suite (`render_test.cpp`, `a6xx_test.cpp`, `command_test.cpp`, `texture_test.cpp`, `ubwc_test.cpp`, etc.) plus IR/bitcode test fixtures |
| `Package.swift`, `Sources/`, `Tests/` | The Swift package: `ArcturusKit` and the `arcturus` tool |
| `helper/` | Rust CLI & library (`arcturus-helper`) for `.stage`/`.kernel` cache inspection, pruning, warmup status, and live log analysis |
| `tools/` | `probe.cpp` (on-device hardware bring-up & microbenchmark probe), `sweep.cpp`, `check-a6xx.py`, `ir3-kernel.cc`, Mesa `ir3` build scripts & patches |

---

## Building & Testing

### Host Unit Tests (macOS / Linux, C++17)
```sh
make test -j4        # Build and execute unit suite against FakeGpu
make check -j4       # Run unit tests + plugin integration tests (macOS)
make helper-test     # Run Rust helper unit tests (cargo test)
make helper          # Build release binary of arcturus-helper
make test-poison     # the same with every byte handed out unzeroed filled with garbage first
make bench-encode    # CPU time of recording a draw, on this machine
make tsan            # Run suite under ThreadSanitizer
make asan            # Run suite under AddressSanitizer
```

With a host Mesa build (`tools/mk-mesa-host.sh`):
```sh
make test MESA=1 -j4
```

### Swift (`ArcturusKit`)

A Swift package over the C interface, built without Mesa and with the fake GPU, so it runs on a Mac:

```sh
swift run arcturus chips             # every Adreno of the engine's table and what it waits for
swift run arcturus find Adreno740v2  # the rows for your phone's GPU (by name or chip id)
swift test
```

In code: `Chip.all`, `Chip.matching("640")`, `Device.fake().makeBuffer(length:)` (`Sources/ArcturusKit`). Buffers and
the chip table are what it wraps so far; pipelines and draws are still the C interface's.

### Target Device Build (iOS / arm64e for hakios)
From the parent kernel workspace (`hakios-gpu`):
```sh
bash ./darwin/userland/arcturus.sh
```
Or standalone with an iOS SDK:
```sh
make ios SDK=/path/to/iPhoneOS16.5.sdk IOS_ARCH=arm64e
```

---

## License & Attribution

Licensed under the **MIT License** (see [LICENSE](LICENSE) and [NOTICE](NOTICE)).  
Hardware register definitions and PM4 encoding conventions are cross-referenced against [Mesa Freedreno](https://gitlab.freedesktop.org/mesa/mesa) (MIT).
