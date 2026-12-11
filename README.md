# LTB VLK

[![CI](https://github.com/LoganBarnes/ltb-vlk/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/LoganBarnes/ltb-vlk/actions/workflows/ci.yml)

A C++ Vulkan Library. Work in progress. See [docs/ROADMAP.md](docs/ROADMAP.md) for open work.

## Requirements

* CMake 3.23+
* A C++23 compiler with `std::expected` and `std::ranges::to` (GCC 14+, Clang 19+, Apple Clang 16+
  or MSVC 19.40+)
* The [Vulkan SDK](https://vulkan.lunarg.com/sdk/home) (headers, loader, and `glslc`).
  The example apps use `VK_KHR_present_mode_fifo_latest_ready`, so use a recent SDK.
* Linux: X11 development libraries (the ImGui GLFW backend calls X11 directly)
* Optional: TBB (`libtbb-dev` / `brew install tbb`) for parallel STL algorithms with libstdc++
* Optional: OpenGL, only for the `raw` example

Other dependencies (GLFW, GLM, ImGui, spdlog, etc.) are downloaded by
[CPM](https://github.com/cpm-cmake/CPM.cmake). Set `CPM_SOURCE_CACHE` to share
downloads between build directories.

## Building

```bash
cmake -B build -DLTB_VLK_BUILD_EXAMPLES=ON -DLTB_VLK_BUILD_TESTS=ON
cmake --build build
```

| Option                     | Default | Description                                                   |
|:---------------------------|:--------|:--------------------------------------------------------------|
| `LTB_VLK_BUILD_EXAMPLES`   | `OFF`   | Build the example apps in `src/ltb/apps`                      |
| `LTB_VLK_BUILD_TESTS`      | `OFF`   | Build the GoogleTest suites in `tests`                        |
| `LTB_VLK_USE_STRICT_FLAGS` | `OFF`   | Treat warnings as errors (only for this project's own targets) |
| `LTB_VLK_BUILD_GUI`        | `ON`    | Build the ImGui integration (`ltb/gui`, `cam::Camera2d`). The examples need it |
| `LTB_VLK_COVERAGE`         | `OFF`   | Instrument the library to measure test coverage (Clang only)  |
| `LTB_VLK_BUILD_RAY_TRACING` | `OFF`  | Build the ray tracing library (`LtbVlk::RayTracing`, `ltb/rt`) and its example. Not available on macOS |

Shaders in `res/shaders` are compiled to SPIR-V in `<build>/shaders` as part of the build.
Without `LTB_VLK_BUILD_EXAMPLES` only the shaders the library loads itself are compiled.

## Using it from another project

The library can be added with CPM or `add_subdirectory`. A project that already defines the
`glfw::glfw`, `glm::glm`, `imgui::imgui`, `magic_enum::magic_enum`,
`spdlog::spdlog` or `cxxopts::cxxopts` packages through CPM keeps its own versions if it adds
them first. Set `LTB_VLK_BUILD_GUI=OFF` if its ImGui is older than the one this library uses.

Objects are created with static `create()` functions that return a `utils::Result`, so an
object that exists is valid and ready to use. Nothing throws. A `Result` has to be used:
ignoring one is a compiler warning (an error with `LTB_VLK_USE_STRICT_FLAGS`).

The Vulkan objects only know about the `window::Window` interface (`ltb/window/window.hpp`),
so any window can be presented to by implementing its three functions. A project with its own
GLFW window wraps the raw handle instead of creating a `window::GlfwWindow`:

```cpp
auto run( GLFWwindow* glfw_window ) -> ltb::utils::Result< void > // Created with GLFW_NO_API
{
    LTB_CHECK( auto const window, ltb::window::ExternalGlfwWindow::create( glfw_window ) );
    LTB_CHECK( auto gpu, ltb::vlk::objs::VulkanGpu::create( window ) );
    LTB_CHECK( auto presentation, ltb::vlk::objs::VulkanPresentation::create( gpu ) );
    // ...
    return ltb::utils::success( );
}
```

Objects keep Vulkan handles rather than references to each other, so they can be moved and
stored in containers. Two rules remain: a window must stay where it is while a GPU created
from it exists, and objects have to be destroyed before the ones they were created from
(declare members in the order they are created).

Shaders embedded in the executable are loaded with `ShaderModuleSettings::spirv_code`
instead of `spirv_file`.

### Ray tracing

The classes that use the Vulkan ray tracing extensions (`VK_KHR_acceleration_structure` and
`VK_KHR_ray_tracing_pipeline`) are in a library of their own, `LtbVlk::RayTracing`, which is
only built with `LTB_VLK_BUILD_RAY_TRACING=ON`. A project that doesn't ask for it doesn't
build or link it. It can't be built on macOS, where MoltenVK doesn't have the extensions.
Its headers are in `ltb/rt`, and its classes are in the `ltb::vlk` namespace:

```cpp
auto settings = ltb::vlk::objs::VulkanGpuSettings{ };
ltb::vlk::enable_ray_tracing( settings );

LTB_CHECK( auto gpu, ltb::vlk::objs::VulkanGpu::create( window, std::move( settings ) ) );
LTB_CHECK( auto const functions, ltb::vlk::RayTracingFunctions::create( gpu.device( ) ) );
// vlk::AccelerationStructure::create_bottom_level( gpu, functions, ... ) for each mesh,
// vlk::AccelerationStructure::create_top_level( gpu, functions, ... ) for the scene, and
// vlk::RayTracingPipeline::create( gpu, functions, ... ) to trace rays into it.
```

`ray-tracing-app` (`src/ltb/apps/ray_tracing`) is a complete example: boxes on a reflective
floor, with shadows. It needs a GPU and driver with both extensions.

## Tests

```bash
ctest --test-dir build -L unit   # CPU only
ctest --test-dir build -L gpu    # Needs a Vulkan device; skipped if none is found
```

GPU tests run on a headless device and are skipped if none is found. Without a GPU,
Mesa's lavapipe driver (`mesa-vulkan-drivers`) provides a software one. Set
`LTB_VLK_REQUIRE_GPU=1` to make a missing device fail the tests instead.

CI (`.github/workflows/ci.yml`) builds everything with strict flags using GCC and Clang,
then runs all tests on lavapipe with the validation layer enabled. A macOS job does the same
with Apple Clang on an Apple Silicon runner, with MoltenVK from Homebrew. A Windows job does
the same with MSVC, on the lavapipe build from [mesa-dist-win](https://github.com/pal1000/mesa-dist-win).

A GPU test fails if the Vulkan validation layer reports an error while it runs. Tests can
also make a Vulkan call fail on a real device to check how the failure is handled (see
`tests/gpu/ltb/vlk/fail_vulkan_call.hpp`).

### Coverage

With Clang or Apple Clang, a coverage build reports which library code the tests run:

```bash
cmake -S . -B build-coverage -DCMAKE_BUILD_TYPE=Debug -DLTB_VLK_COVERAGE=ON -DLTB_VLK_BUILD_TESTS=ON
cmake --build build-coverage
scripts/coverage.sh build-coverage   # Prints totals, writes build-coverage/coverage/html
```

Source files that no test uses are counted as 0%. The Linux Clang CI job runs this, puts the
totals in the run's summary, attaches the HTML report and uploads the results to Codecov.

## Examples

| App              | Description                                                                 |
|:-----------------|:----------------------------------------------------------------------------|
| `api-app`        | Low-level demo built directly on the `ltb::vlk` wrappers                    |
| `objs-app`       | The same scene built on the higher-level `ltb::vlk::objs` helpers           |
| `particles-app`  | Compute-shader particle simulation                                          |
| `particles2-app` | Particle simulation with fixed-step compute updates                         |
| `headless-app`   | Runs the update loop with no window or GPU                                  |
| `share-app`      | Shares rendered output between processes (Linux, Windows, macOS)           |
| `raw-app`        | GLFW/OpenGL scratch app (built only if OpenGL is found)                     |

## Sharing output between processes

`share-app` shows how separate processes can render on the GPU and share the results
without copying them through the CPU. Start one display, then any number of producers:

```bash
./build/src/ltb/apps/share-app --display          # Opens a window
./build/src/ltb/apps/share-app --share            # Run in as many terminals as you like
./build/src/ltb/apps/share-app --share --hue 0.3 --size 256 --fps 30
```

Each producer renders offscreen into images whose memory is exported as file descriptors
(`VK_KHR_external_memory_fd`). It sends those descriptors to the display over a Unix domain
socket (`SCM_RIGHTS`), and the display imports the memory and draws every producer as a tile.

* Producers double-buffer. A producer only renders into an image after the display has
  released it, and each hand-off uses a queue family ownership transfer through
  `VK_QUEUE_FAMILY_EXTERNAL`, so the display never reads a half-written frame.
* Memory can only be shared on the same GPU and driver. The display checks each producer's
  device and driver UUIDs and rejects mismatches with a message explaining why.
* `--socket <address>` picks where the display listens (default
  `$XDG_RUNTIME_DIR/ltb-vlk-share.sock` on Linux, `ltb.ipc.ltb-vlk-share` on macOS). Ctrl+C
  shuts either mode down cleanly.

That describes Linux. Windows shares NT handles over a named pipe instead. macOS backs each
image with an IOSurface (`VK_EXT_metal_objects`) and sends the surface's Mach port in a Mach
message to a port the display registered with launchd.

The app only uses two platform-neutral library interfaces, so supporting another platform
means adding a backend for each, without changing the app:

| Interface | What it does | Linux backend | Windows backend | macOS backend |
|:--|:--|:--|:--|:--|
| `vlk::SharedImage` (`ltb/vlk/shared_image.hpp`) | Create, export and import images with shared memory | Opaque fds (`VK_KHR_external_memory_fd`) | NT handles (`VK_KHR_external_memory_win32`) | IOSurfaces (`VK_EXT_metal_objects`), sent as Mach ports |
| `ipc::Channel` (`ltb/ipc/channel.hpp`) | Send messages and native handles between processes | Unix socket + `SCM_RIGHTS` | Named pipe + `DuplicateHandle` | Mach messages; launchd (`bootstrap_check_in`) finds the listener |

Each header documents what a new backend has to implement. `share-app` is built and tested on
Linux, Windows and macOS (Apple Silicon, MoltenVK).

### Useful References

* [Diagrams](https://github.com/David-DiGioia/vulkan-diagrams#introduction)
* [Object Graph](https://gpuopen.com/learn/understanding-vulkan-objects/)
* [Bootstrap API](https://github.com/charles-lunarg/vk-bootstrap/blob/main/example/triangle.cpp)
* [Headless](https://github.com/SaschaWillems/Vulkan/blob/master/examples/computeheadless/computeheadless.cpp)

### Notes

| Thing                 | Description                                                                      |
|:----------------------|:---------------------------------------------------------------------------------|
| Render Pass           | Specifies the color/depth attachments used by a pipeline                         |
| Descriptor Set Layout | A collection of shader bindings (samplers/images, uniform/storage buffers, etc.) |
| Descriptor Set        | Actual descriptor to which the image/buffer/etc. can be bound                    |
| Pipeline Layout       | All descriptor layouts and push constant ranges used by the shader pipeline      |
| Pipeline              | The full specification and settings for a shader pipeline                        |

* Descriptor Set
  * Descriptor Set Layout
  
* Pipeline Layout
  * Descriptor Set Layouts
  * Push Constant Ranges

* Pipeline
  * Render Pass
  * Pipeline Layout
  * Shader Modules
  * Input Bindings/Attributes
  * Rasterization State
  * Multisample State
