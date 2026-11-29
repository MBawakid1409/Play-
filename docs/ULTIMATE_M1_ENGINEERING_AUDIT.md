# Play! Ultimate M1 — Engineering Audit

## Scope
This branch is an experimental development line for the iPad Air 5 (Apple M1), with iPadOS 16.2 and the existing TrollStore/JIT workflow treated as compatibility constraints. The original `master` branch remains untouched.

## Current test baseline (user-reported)
- Game: Jak and Daxter: The Precursor Legacy (USA)
- Renderer: Vulkan
- Observed rate: approximately 15–16 FPS
- OpenGL: slower in the user's tests and shows visual artifacts.
- Vulkan: faster than OpenGL, but visual corruption/noise remains.
- MetalFX toggle: no perceptible performance change in the user's tests.

These are qualitative observations, not a reproducible benchmark yet. Test scene, resolution, speed percentage, JIT state, and exact build identifier should be recorded before comparing patches.

## Source review observations
- `Source/ui_ios/MetalFXUpscaler.mm` obtains Metal textures through `VK_EXT_metal_objects`, encodes a MetalFX spatial scaler command buffer, commits it, and waits synchronously for completion.
- The synchronous wait is a potential GPU/CPU pipeline serialization point. It must not simply be removed: Vulkan/Metal resource ownership, image layouts, queue ordering, and completion synchronization must be proven correct first.
- MetalFX spatial upscaling only affects the presentation/upscaling path. It cannot directly accelerate MIPS EE/VU emulation. The lack of a visible FPS improvement is therefore not surprising if emulation is the dominant bottleneck.
- `Source/ee/VuExecutor.cpp` caches compiled VU basic blocks by instruction hash and range, reuses matching compiled code, and compiles new blocks via `CVuBasicBlock::Compile()`. This is performance-sensitive code; changing it without profiling and correctness tests is high risk.
- `Source/ee/VuBasicBlock.cpp` contains detailed VU pipeline/stall handling. Do not weaken timing or hazard logic as a speculative speed hack.
- `Source/MipsJitter.cpp` is a small specialization layer over the generic Jitter implementation. The actual host code generation and architecture-specific backend need to be traced before proposing ARM64 optimizations.
- `.github/workflows/build-ios.yaml` builds Release for iOS using CMake/Xcode, recursive submodules, Vulkan SDK 1.4.309.0, then packages the app as an IPA. Cydia packaging is explicitly allowed to fail without failing the workflow.

## Immediate engineering plan
1. Establish a reproducible baseline on the exact IPA/build commit. Record JIT state, renderer, internal resolution, scene, FPS, and emulation speed if exposed.
2. Inspect the actual MIPS Jitter backend and host architecture selected for iOS/arm64. Identify whether the build uses native ARM64 code generation or an interpreter/fallback path.
3. Profile EE, VU0, VU1, GS, and presentation separately. Do not assume Jak's bottleneck from FPS alone.
4. Inspect Vulkan present synchronization and MetalFX interop. Design asynchronous synchronization only after validating Vulkan/Metal ordering and resource lifetime.
5. Make one isolated change per commit, run iOS Release build, then compare the same repeatable game scene and test additional titles.
6. Keep experimental settings opt-in and preserve safe defaults. Do not claim compatibility for Ratchet & Clank, Sly Cooper, God of War, or Gran Turismo 4 until tested.

## Acceptance criteria
- Build completes and IPA installs on iPadOS 16.2 using the user's established signing/TrollStore workflow.
- No regressions in launch, save/load, audio, or renderer stability.
- Performance changes are measured against the same scene and settings.
- Visual correctness is checked for Vulkan and OpenGL separately.
- Each optimization is independently revertible.

## Safety rule
Do not merge experimental work into `master` or replace the user's known-good IPA until the user has tested the artifact and explicitly approves promotion.
