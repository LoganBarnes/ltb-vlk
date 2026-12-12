# Roadmap and Open Work

Where things stand after the November 2026 code review, and what's left to do.

- The original review report (private, shared from the owner's claude.ai account):
  <https://claude.ai/artifact/Rig2odvTo5Pw3fpGqU85uR>
- The sections from "1. Windows backend" down were checked against `main` at `ef56c1c`
  (25 Nov 2026). The handoff section is newer.

## Handoff: where things stand (28 Nov 2026)

Written for whoever (person or model) picks this up next. It supersedes the older sections
below where they disagree: those were written before the refactors listed here, so they may
name functions that no longer exist (`initialize()`, `start_frame()`, ...).

### What changed on 28 Nov 2026

All of this is merged into `main` (at `65da5bd`).

- **Window interface.** `ltb::vlk` no longer calls GLFW. It takes a `window::Window`
  (`include/ltb/window/window.hpp`), implemented by `GlfwWindow` and `ExternalGlfwWindow`.
- **Factories.** Every class is created with a static `create()` returning a
  `utils::Result`. There is no `initialize()`, `is_initialized()` or `reset()`. Objects
  keep Vulkan handles, not references to each other, so they can be moved. See
  `CODE_GOALS.md` for the rules this relies on.
- **`utils::Result`** is a `[[nodiscard]]` class deriving from `std::expected`.
  `tl::expected` is gone. Only `and_then` is re-implemented.
- **Frames.** `VulkanCommandAndSync::render_frame` and `submit_frame` take a function that
  records the frame's commands and do everything around it. `render_frame` recovers from
  a failed frame: it returns the error, and the swapchain has to be rebuilt before the next
  frame. `VulkanPresentation::begin_render_pass` returns a scope that ends the pass.
- **Tests.**
  - GPU tests fail on any Vulkan validation error
    (`tests/gpu/ltb/vlk/validation_error_tests.cpp`).
  - `FailVulkanCall` (`tests/gpu/ltb/vlk/fail_vulkan_call.hpp`) makes a Vulkan call fail on
    a real device. Only `vkCreateBuffer`, `vkAllocateMemory`, `vkBindBufferMemory` and
    `vkMapMemory` can fail so far; each new function needs a small forwarding function in
    `fail_vulkan_call.cpp`.
  - `HeadlessSurfaceWindow` (`tests/gpu/ltb/vlk/headless_surface_window.hpp`) gives tests a
    presentable surface without a display.
  - A file that ignores a `Result` has to fail to compile (`tests/compile_fail`).
- **Coverage.** `-DLTB_VLK_COVERAGE=ON` (Clang only) plus `scripts/coverage.sh <build dir>`.
  Measured on macOS: 52% of lines, 42% of branches, counting files no test uses as 0%. CI
  uploads Linux coverage to Codecov.

### Frame failure tests (branch `frame-fault-injection`)

Step 1 of the next steps below.

- `FailVulkanCall` can fail `vkAcquireNextImageKHR`, `vkQueueSubmit` and
  `vkQueuePresentKHR`. The queue functions find their device through a replaced
  `vkGetDeviceQueue` that remembers which device each queue came from.
  `FailVulkanCallSettings` can limit a fault to a number of calls (`calls_to_fail`), or call
  the real function and then report an error (`call_real_function`, for a present that
  reports out of date).
- `RenderFrameFaultTest` fails each step of `render_frame`, rebuilds the swapchain, and
  checks that rendering continues without hangs or validation errors.
- GPU and unit tests have a 60 s CTest timeout, so a hang fails instead of stalling CI.
- Two bugs the tests found, now fixed:
  - **A failed submit hung the next frame.** The fence was reset for a submission that
    never happened, and the next frame waited on it forever (`render_frame` and
    `submit_frame`). `VulkanCommandAndSync` now skips that wait.
  - **A failed present left a semaphore signaled.** Reusing it was a validation error.
    Abandoning a frame now waits for whichever semaphore nothing waited for. If that
    cleanup submit fails too, the next frame retries it before acquiring an image, and
    returns the error if it fails again.
- `VulkanPresentation::rebuild` keeps the current swapchain settings unless new ones are
  given (it used to reset them to defaults).

### Pipeline and GUI tests (branch `pipeline-tests`)

Step 2 of the next steps below.

- `VulkanGraphicsPipeline` renders into an `OffscreenTarget`
  (`tests/gpu/ltb/vlk/offscreen_target.hpp`), and the test reads the pixels back.
  `VulkanComputePipeline` runs a shader on a storage buffer, and the test checks the
  results. Both also have tests for each of their settings checks, and a failure test for
  each Vulkan call they make (six more `FailVulkanCall` functions).
- Shaders only the tests use are in `tests/gpu/shaders`. The test build compiles them, and
  `test_spirv_file()` (`tests/gpu/ltb/vlk/gpu_commands.hpp`) finds them.
- `ImguiGlfwVulkanSetup` refuses a null window, and draws frames to a hidden GLFW window.
  The second test skips without a display.
- `simple_mesh_2.cpp` was entirely commented out, so it's deleted.
- Coverage on macOS: 71% of lines and 58% of branches (from 52% and 42%).

### Lost devices and the recovery demo (branch `device-lost`)

Steps 3 and 4 of the next steps below.

- **The decision:** on a lost device, the app exits and the watchdog restarts it. Recreating
  everything in-process was tried and dropped. A lost device is rare, often caused by a bug
  or the driver, and comes back after an in-process recovery. A restart also clears the
  driver's state. Everything else (a failed frame, an out-of-date swapchain) is recovered
  from in-process, since it's cheap and often temporary.
- `utils::Error` has a `Kind`: `General` or `DeviceLost`. `VK_CHECK` and the new
  `LTB_MAKE_UNEXPECTED_VULKAN_ERROR` (`include/ltb/vlk/check.hpp`) give
  `VK_ERROR_DEVICE_LOST` the `DeviceLost` kind, so it reaches the app from anywhere
  (acquire, submit, present, waiting, or a swapchain rebuild). `append_message` keeps the
  kind.
- `tests/gpu/ltb/vlk/recovery_demo_tests.cpp` is the pattern to copy: `RecoveringRenderer`
  renders through injected failures, retries a failed swapchain rebuild on the next frame,
  and reports `FrameOutcome::DeviceLost` so the main loop can exit.
- `FailVulkanCall` can make several functions fail at once (one fault per function), and
  can now fail `vkCreateSwapchainKHR`.

### Ray tracing (branch `ray-tracing`, 10 Dec 2026)

- `LTB_VLK_BUILD_RAY_TRACING` (off by default, refused on macOS) builds a second library,
  `LtbVlk::RayTracing`, from `include/ltb/rt` and `src/ltb/rt`. Its classes are in
  `ltb::vlk`: `RayTracingFunctions`, `AccelerationStructure`, `RayTracingPipeline`, and
  `enable_ray_tracing()` for the GPU settings. `ray-tracing-app` is the example.
- The ray tracing functions are extension functions, which the Vulkan library doesn't
  export. `RayTracingFunctions` looks them up from the device and is passed to the `vk::`
  calls as their dispatcher. Vulkan-Hpp 1.4.335 to 1.4.337 only take a dispatcher that
  `vk::detail::isDispatchLoader` is specialized for, so `ray_tracing_functions.hpp`
  specializes it for those versions. Earlier and later versions don't have the trait.
- Changes to the main library, which every platform builds:
  - `DeviceSettings::extra_features` enables features from Vulkan's other feature
    structs (`vlk::DeviceFeatures`, `include/ltb/vlk/device_features.hpp`). Only a GPU
    that supports them is selected.
  - `VulkanBuffer` allocates device-address memory for a buffer with the usage
    `eShaderDeviceAddress` (`DeviceMemorySettings::allocate_flags`), and
    `buffer_device_address()` returns the address.
  - These are tested in the main suites (`device_features_tests.cpp` in `tests/unit` and
    `tests/gpu`), so they run on every platform, including macOS.
- Tested on Linux with RADV (Radeon 890M) and lavapipe: the unit and GPU tests in
  `tests/*/ltb/rt` pass, and the example runs without validation errors. The Linux and
  Windows "full" CI jobs build it and run its tests on lavapipe.
- Tested on Windows (11 Dec 2026) with an RTX 4070 Ti, MSVC 14.52 and Vulkan SDKs
  1.4.335 and 1.4.363: everything builds and all tests pass with both, and the example
  runs and resizes without errors (checked with 1.4.363).
- Not done:
  - **No failure tests for the Vulkan calls.** `FailVulkanCall` replaces functions the
    Vulkan library exports, and these are looked up from the device instead.
  - **One build at a time.** Each acceleration structure is built with its own submit
    and wait. A scene that changes every frame would want to rebuild or refit the top
    level structure inside the frame's commands.
  - **Triangles and closest-hit shaders only.** No any-hit, intersection or callable
    shaders, and every instance uses the first hit group.
  - **Fixed formats and depth.** Positions are three 32 bit floats, indices are 32 bit,
    and only the ray generation shader traces rays (a recursion depth of 1). Each becomes
    a setting when something needs another value.

### How to check a change

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DLTB_VLK_USE_STRICT_FLAGS=ON \
  -DLTB_VLK_BUILD_EXAMPLES=ON -DLTB_VLK_BUILD_TESTS=ON
cmake --build build && ctest --test-dir build
# Add -DLTB_VLK_BUILD_RAY_TRACING=ON (not on macOS) to build and test the ray tracing library.

# The configuration host projects use. CI builds it too.
cmake -S . -B build-no-gui -DCMAKE_BUILD_TYPE=Debug -DLTB_VLK_USE_STRICT_FLAGS=ON \
  -DLTB_VLK_BUILD_GUI=OFF -DLTB_VLK_BUILD_EXAMPLES=OFF -DLTB_VLK_BUILD_TESTS=ON
cmake --build build-no-gui && ctest --test-dir build-no-gui
```

- Last local result (macOS, Apple Clang 21, MoltenVK): 135 tests pass with the GUI, 132
  without.
- The example apps aren't tested automatically. Run the ones a change touches and watch
  the log for `[error]` and `Validation Layer:` lines. `share-app --display` plus
  `share-app --share` exercises a clean shutdown on Ctrl+C.
- Format with CLion's bundled clang-format. Other versions disagree with it on existing
  code.
- The owner's workflow: work on a branch, then merge into `main` with `--no-ff` and push,
  when asked to.

### Not verified

- **Windows.** CI has a Windows job now (MSVC, lavapipe from mesa-dist-win). It builds
  everything, including `shared_image_win32.cpp` and the `FailVulkanCall` link trick, and
  runs every test except `SharedImageTest`, since lavapipe there has no
  `VK_KHR_external_memory_win32`. So image sharing on Windows was last tested on a real
  machine on 25 Nov 2026. The job's results after the `device-lost` merge weren't checked
  from that session (`gh` isn't installed on the Mac); look at the first run.
- **Linux**, for the frame changes: `render_frame`, `submit_frame` and the recovery path
  were only run on macOS. CI will show whether they pass on lavapipe.
- **A suboptimal acquire.** `render_frame` keeps rendering and relies on the present also
  reporting suboptimal to ask for a rebuild. If only the acquire reports it, no rebuild is
  requested.

### Next steps, in order

The library is meant for flight code that has to keep running when one thing fails, so
robustness comes first.

1. ~~**Force the failures that are still untested.**~~ Done, see "Frame failure tests"
   above.
2. ~~**Test the classes that have no tests.**~~ Done, see "Pipeline and GUI tests" above,
   except for:
   - `dd/lines_pipeline_2.cpp`: nothing in this repo uses it. The owner is checking whether
     a parent project does before deciding to test or delete it. Testing it offscreen
     would need a `create( gpu, RenderPass, settings )` overload, like
     `VulkanGraphicsPipeline` has.
   - `gui/imgui_utils.cpp`: needs an ImGui frame, which needs a renderer backend.
3. ~~**Decide what a lost device means.**~~ Done: the app exits and the watchdog restarts
   it. See "Lost devices and the recovery demo" above.
4. ~~**An example that recovers.**~~ Done, as a test (`recovery_demo_tests.cpp`). The
   example apps still exit on any render error.
5. **Windows.** The CI job is done. Still to do on the Windows machine: run
   `SharedImageTest` (CI can't), and check that Ctrl+C shuts `share-app` down cleanly.

Smaller things:

- `clean_up()` on the apps is deliberately still there: it returns errors, and the owner
  doesn't want RAII forced where errors need returning.
- Many error messages are still "x invalid". `CODE_GOALS.md` asks for what failed and what
  to do. The ones a user of the library can trigger were done; the rest are internal checks.
- `ImguiGlfwVulkanSetup` accepts any GLFW window but nothing else. A GUI interface for
  non-GLFW windows would be a separate, larger change.
- `api-app` and the share producer use Vulkan directly, so they don't use `render_frame`.

## Current state

| Branch | State |
|:--|:--|
| `main` | Everything in the handoff section above, on top of the November 2026 review fixes. CI builds with GCC 14 and Clang 19 on lavapipe (Linux) and Apple Clang on MoltenVK (macOS), and MSVC on lavapipe (Windows, without the image-sharing tests). The Windows backends were last built (MSVC 14.52, strict flags) and tested on Windows on 25 Nov 2026 (`windows-backend` merged at `352c491`). |

## 1. Windows backend (merged)

### What's there

| File | What it does |
|:--|:--|
| `src/ltb/ipc/windows/win_handle.cpp` | `WinHandle` owns an NT `HANDLE` (`CloseHandle` on destruction). It's `ipc::NativeHandle` on Windows. |
| `src/ltb/ipc/windows/channel.cpp` | `Channel` over message-mode named pipes. Handles are duplicated into the peer process with `DuplicateHandle` and their values sent in a header before the payload. Undelivered duplicates are closed again. Reads call `PeekNamedPipe` first so they never block. `ChannelListener` keeps one instance waiting with overlapped `ConnectNamedPipe`, so `accept()` doesn't block. The first instance uses `FILE_FLAG_FIRST_PIPE_INSTANCE`, so a second listener fails with a clear error. Address: `\\.\pipe\<name>-<session id>`. |
| `src/ltb/vlk/shared_image_win32.cpp` | `SharedImage` memory as NT handles (`VK_KHR_external_memory_win32`, `eOpaqueWin32`). Exports with `vkGetMemoryWin32HandleKHR`. Importing an NT handle doesn't give it to Vulkan, so the caller closes it (`WinHandle` does). |
| `src/ltb/vlk/shared_image.cpp` + `shared_image_backend.hpp` | Common `SharedImage` code for Linux and Windows. Each platform only implements 4 functions (handle type, extensions, import, export). |

CMake picks `src/ltb/ipc/<platform>/` automatically, `LTB_IPC_SUPPORTED` (in
`ltb/ipc/native_handle.hpp`) marks platforms with backends, and `share-app` is built on
Linux and Windows. The `Channel` and `SharedImage` tests are platform-neutral; on Windows
the `Channel` test sends an event handle and checks the received copy is the same event.

### Status

Built with MSVC 14.52 + Ninja and `LTB_VLK_USE_STRICT_FLAGS=ON`, then run on Windows 11
with an NVIDIA RTX 4070 Ti:

- All unit tests (including `ChannelTest.*`) and GPU tests (including `SharedImageTest.*`,
  with `LTB_VLK_REQUIRE_GPU=1`) pass.
- `share-app --display` with several `--share` producers shows every producer's tile.
  Producers can leave and join, a second display fails with a clear error, and a producer
  without a display explains how to start one.

Building took three small fixes: logging `deviceName` with `.data( )` (MSVC rejects
brace-initializing `std::string` from `vk::ArrayWrapper1D`), defining
`ChannelListener`'s default constructor out of line on Windows, and
`_CRT_SECURE_NO_WARNINGS` for the test targets.

### Still to do

1. Check Ctrl+C shuts `share-app` down cleanly on Windows (only forced kills were tested).
2. ~~Add a Windows job to CI.~~ Done, with lavapipe from mesa-dist-win. Lavapipe on
   Windows has no `VK_KHR_external_memory_win32`, so `SharedImageTest` only runs on a
   real Windows machine.

### Things to watch

- `PeekNamedPipe` / `GetOverlappedResult` / `ConnectNamedPipe` details in `channel.cpp`.
  They follow the documentation but are the most likely to surprise.
- `shared_image_win32.cpp` defines `VK_USE_PLATFORM_WIN32_KHR` before its first include so
  the Vulkan headers declare the Win32 types. If it fails to compile, check include order.
- `DuplicateHandle` needs the peer opened with `PROCESS_DUP_HANDLE` (plus `SYNCHRONIZE`, to
  detect that it exited). That's fine for processes of the same user.
- `common.cpp` in `share-app`: only `SIGINT` (Ctrl+C) is delivered on Windows, not `SIGTERM`.

## 2. macOS backend (done)

### What's there

| File | What it does |
|:--|:--|
| `include/ltb/ipc/native_handle.hpp`, `src/ltb/ipc/macos/mach_port.cpp` | `MachSendRight` owns one reference to a Mach port send right (`mach_port_deallocate` on destruction). It's `ipc::NativeHandle` on macOS. `MachReceiveRight` (`ltb/ipc/mach_port.hpp`) owns a receive right, with its queue limit raised from 5 to `MACH_PORT_QLIMIT_LARGE`. |
| `src/ltb/ipc/macos/channel.cpp` | `Channel` over Mach messages. The listener registers a port with launchd (`bootstrap_check_in`) under the address (`ltb.ipc.<name>`), and clients find it with `bootstrap_look_up`. A client allocates both sides' ports and sends the listener its side's receive right, so neither connect nor accept ever waits. Handles go as copied send rights in port descriptors, and the payload is inline. A no-senders notification on each side's own port reports a closed peer. Stray or malformed messages are destroyed, which releases their rights. |
| `src/ltb/vlk/shared_image_metal.cpp` | `SharedImage` backed by IOSurfaces (`VK_EXT_metal_objects`). `create()` passes `VkImportMetalIOSurfaceInfoEXT` with no surface, so MoltenVK makes one. `export_handle()` gets it back with `vkExportMetalObjectsEXT` and returns `IOSurfaceCreateMachPort`. `import()` uses `IOSurfaceLookupFromMachPort`. Each side binds memory of its own, so the info's memory type and size are informational. Implements `shared_image.hpp` directly; `shared_image.cpp` is now Linux/Windows only. |

Supporting changes: `ImageSettings::p_next` (to chain the Metal structs). Device selection now
always enables `VK_KHR_portability_subset` when the device supports it, even if the caller
replaced the default extension list (the spec requires it; `share-app` and the GPU tests
replace the list and were getting a validation error). `version_tests.cpp` ignores
`-Wold-style-cast` under Apple Clang, as `ltb/vlk/vulkan.hpp` already does.

### Status

Built with Apple Clang 21 and `LTB_VLK_USE_STRICT_FLAGS=ON`, Vulkan SDK 1.4.328.1 (MoltenVK),
then run on macOS 27.2 with an Apple M1 on 25 Nov 2026:

- All unit tests (including `ChannelTest.*`) and GPU tests (including `SharedImageTest.*`,
  with `LTB_VLK_REQUIRE_GPU=1`) pass.
- `share-app --display` with several `--share` producers shows every producer's tile. Producers
  can join and leave (Ctrl+C or `kill -9`). Ctrl+C on the display shuts it and its producers
  down cleanly. A second display fails with a clear error, and so does a producer with no
  display running. The debug build (validation layer on) logs no validation errors.

### Still to do

1. Only tested on Apple Silicon. On Intel Macs with discrete GPUs, IOSurface-backed textures may
   need managed storage and explicit synchronization.

### Things to watch

- launchd answers `bootstrap_check_in` for a name another process holds with "permission
  denied", not "service active", so `listen()` looks the name up to report it properly.
- launchd service names are per user and login session. A display started in a GUI terminal
  and a producer started over SSH may not see each other.
- Sending never blocks: a full queue (over 1000 unread messages) is reported as an error.

## 3. Open review items

### Build and config

- **Install/export** (`install()`, `INSTALL_INTERFACE` include dirs, a package config) so
  other projects can `find_package(LtbVlk)`. Deferred as a design decision.

### API and design

- **Boilerplate repeated across the apps:**
  - The uniform-descriptor write block is copy-pasted ~7 times. A library helper such as
    `write_buffer_descriptors( sets, binding, VulkanBuffer )` would replace them.
  - `update_camera_uniforms` is identical in the `api` and `objs` apps.
  - Per-frame "dirty" tracking (`camera_frames_updated_`, `compute_frames_updated_`) is
    hand-rolled in each app. A small `PerFrameUniform< T >` would cover it.
  - Staging-buffer uploads are hand-written in `api`/`objs`, though `vlk::copy_buffer`
    exists.
  - The `api` app stays as the deliberately low-level demo.
- **Memory-layout footgun.** `append_memory_size_n( layout, sizeof( T ), n )` silently means
  "no alignment", because `sizeof` converts to a `vk::MemoryRequirements` with alignment 0.
  All call sites pass the device's alignment now, but the trap remains. Also,
  `append_memory_size_n` clears the layout despite its name.
- **`VulkanPresentation::rebuild`** compares the requested size against the clamped size it
  actually created, so `IfSizeChanged` can rebuild when nothing changed. (It used to reset
  the swapchain settings too; that's fixed.)

### Smaller items (confirmed still open)

- **Swapchain:** `compositeAlpha` is hard-coded to `eOpaque`, and `image_usage` isn't
  checked against the surface's `supportedUsageFlags`.
- **`lines_2d.vert`:** add a comment on why its `mat3` push constant is a `glm::mat3x4` on
  the C++ side (std430 pads each column to 16 bytes).
- **`ShaderModuleSettings::name`** is a raw `char const*` that can easily dangle.
- **`Error::operator==`** ignores severity, and `operator!=` is redundant in C++20.
- **`Timer::duration_since_start`** should be `const`.
- **`GLFW_SAMPLES`** is set for windows, but has no effect with Vulkan.
- **`Camera2d`:** mouse-wheel zoom (`0.9^wheel`) is unclamped, so the width can underflow.
- **`raw-app`:**
  - Its `main` returns 0 when initialization fails.
  - It forces the EGL context API.
  - Its GL setup is commented out.
- **`headless-app`:** does no GPU work despite its name.
- **`json_settings.hpp` / `json_utils.hpp`** include `nlohmann/json.hpp`, but nlohmann_json
  isn't a dependency, so they can't be compiled in this repo. Add the dependency (and
  tests) or remove the headers.
- **clang-tidy:** 19 findings that predate the review, mostly
  `modernize-use-trailing-return-type` in `units.hpp`, plus naming findings on forward
  declarations of third-party types.

### Tests still worth adding

- **CPU only:**
  - Memory layout and alignment helpers.
  - `find_memory_type_index` with fake `PhysicalDeviceMemoryProperties`.
  - `single_loop_iteration` timing (step counts, `max_frame_time`, pause, `time_scale`).
- **GPU:**
  - A start/end frame loop under validation layers.
  - An offscreen `LinesPipeline2` render with pixel readback (if it stays; see step 2).
    `OffscreenTarget` does the rendering and readback.

## 4. Known issues

- **NVIDIA device-lost flake.** On the RTX 4050 laptop GPU, `vkCreateDevice` occasionally
  returns `VK_ERROR_DEVICE_LOST`. Affected GPU tests skip rather than fail. It hits old
  tests as well as new ones, never happens on lavapipe, and looks like the discrete GPU
  waking from a power-saving state. Use `VK_DRIVER_FILES=.../lvp_icd.json` for reliable
  local runs.
- **Synchronization validation.** It couldn't be enabled locally: neither
  `VK_KHRONOS_VALIDATION_VALIDATE_SYNC` nor a `vk_layer_settings.txt` had an effect. The
  compute/graphics barrier in the particles apps is therefore justified by reading the code,
  not by a validation run. Worth retrying with `vkconfig`.
- **Two apps untested in some situations.** `share-app` and the swapchain "out of date
  without a resize" path haven't been exercised by minimizing a window (on X11, GLFW may not
  report 0×0 when minimized).
