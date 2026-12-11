# ##############################################################################
# A Logan Thomas Barnes project
# ##############################################################################
include(GoogleTest)

# Creates one test executable from every `.cpp` file under `directory` (tests are in
# `*_tests.cpp`, anything else is a helper they share) and registers each test case
# with CTest under the given label.
#
#   unit: CPU only, always runnable.            `ctest -L unit`
#   gpu:  needs a Vulkan device (skips if none). `ctest -L gpu`
function(ltb_vlk_add_test_suite directory label)
  file(
    GLOB_RECURSE
    ${directory}_TEST_SOURCES
    LIST_DIRECTORIES
    false
    CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_LIST_DIR}/${directory}/*.cpp
  )
  if (NOT LTB_VLK_BUILD_GUI)
    # cam::Camera2d and everything in gui need ImGui.
    list(FILTER ${directory}_TEST_SOURCES EXCLUDE REGEX "/ltb/(cam|gui)/")
  endif ()
  if (NOT LTB_VLK_BUILD_RAY_TRACING)
    list(FILTER ${directory}_TEST_SOURCES EXCLUDE REGEX "/ltb/rt/")
  endif ()

  set(target ltb_vlk_${directory}_tests)

  add_executable(
    ${target}
    ${${directory}_TEST_SOURCES}
  )
  target_link_libraries(
    ${target}
    PRIVATE
    LtbVlk::LtbVlk
    $<TARGET_NAME_IF_EXISTS:LtbVlk::RayTracing>
    LtbVlk::warnings
    GTest::gtest_main
    # dlsym, for the Vulkan function replacements in the GPU tests.
    ${CMAKE_DL_LIBS}
  )
  target_include_directories(
    ${target}
    PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/${directory}
  )
  target_compile_definitions(
    ${target}
    PRIVATE
    # Tests read env vars with std::getenv, which MSVC deprecates.
    $<$<PLATFORM_ID:Windows>:_CRT_SECURE_NO_WARNINGS>
  )
  gtest_discover_tests(
    ${target}
    PROPERTIES
    LABELS
    ${label}
    # Every test takes seconds at most. A frame that waits for a fence nothing will
    # signal hangs forever, and this turns that into a failure.
    TIMEOUT
    60
  )
endfunction()

ltb_vlk_add_test_suite(unit unit)
ltb_vlk_add_test_suite(gpu gpu)

# Shaders only the GPU tests use. They are compiled into the build directory, and the
# tests find them through `LTB_VLK_TEST_SPIRV_DIR`.
file(
  GLOB
  ltb_vlk_test_shaders
  CONFIGURE_DEPENDS
  ${CMAKE_CURRENT_LIST_DIR}/gpu/shaders/*.vert
  ${CMAKE_CURRENT_LIST_DIR}/gpu/shaders/*.frag
  ${CMAKE_CURRENT_LIST_DIR}/gpu/shaders/*.comp
)
if (LTB_VLK_BUILD_RAY_TRACING)
  file(
    GLOB
    ltb_vlk_ray_tracing_test_shaders
    CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_LIST_DIR}/gpu/shaders/*.rgen
    ${CMAKE_CURRENT_LIST_DIR}/gpu/shaders/*.rmiss
    ${CMAKE_CURRENT_LIST_DIR}/gpu/shaders/*.rchit
  )
  list(APPEND ltb_vlk_test_shaders ${ltb_vlk_ray_tracing_test_shaders})
endif ()
set(ltb_vlk_test_spirv_dir ${CMAKE_CURRENT_BINARY_DIR}/shaders)
set(ltb_vlk_test_spirv_files)
foreach (shader_file ${ltb_vlk_test_shaders})
  get_filename_component(shader_name ${shader_file} NAME)
  set(spirv_file ${ltb_vlk_test_spirv_dir}/${shader_name}.spv)
  # Ray tracing shaders need SPIR-V 1.4, which glslc only writes for Vulkan 1.2 and up.
  set(shader_args)
  if (shader_file MATCHES "\\.(rgen|rmiss|rchit)$")
    set(shader_args --target-env=vulkan1.2)
  endif ()
  add_custom_command(
    OUTPUT
    ${spirv_file}
    COMMAND
    ${CMAKE_COMMAND} -E make_directory ${ltb_vlk_test_spirv_dir}
    COMMAND
    $<TARGET_FILE:Vulkan::glslc> ${shader_args} ${shader_file} -o ${spirv_file}
    DEPENDS
    ${shader_file}
    VERBATIM
  )
  list(APPEND ltb_vlk_test_spirv_files ${spirv_file})
endforeach ()
add_custom_target(
  ltb_vlk_test_spirv
  DEPENDS
  ${ltb_vlk_test_spirv_files}
)
add_dependencies(ltb_vlk_gpu_tests ltb_vlk_test_spirv)
target_compile_definitions(
  ltb_vlk_gpu_tests
  PRIVATE
  LTB_VLK_TEST_SPIRV_DIR="${ltb_vlk_test_spirv_dir}"
)

# `utils::Result` has to be used. Ignoring one is a warning, so this is only a compile
# error (and only checked) when warnings are errors.
if (LTB_VLK_USE_STRICT_FLAGS)
  add_executable(
    ltb_vlk_ignored_result
    EXCLUDE_FROM_ALL
    ${CMAKE_CURRENT_LIST_DIR}/compile_fail/ignored_result.cpp
  )
  target_link_libraries(
    ltb_vlk_ignored_result
    PRIVATE
    LtbVlk::LtbVlk
    LtbVlk::warnings
  )
  add_test(
    NAME
    ResultTests.IgnoredResultDoesNotCompile
    COMMAND
    ${CMAKE_COMMAND}
    --build
    ${CMAKE_BINARY_DIR}
    --target
    ltb_vlk_ignored_result
  )
  set_tests_properties(
    ResultTests.IgnoredResultDoesNotCompile
    PROPERTIES
    LABELS
    unit
    # The build has to fail, and because of the ignored result (GCC and Clang name the
    # attribute, MSVC reports C4834 or C4858).
    PASS_REGULAR_EXPRESSION
    "error:[^\n]*nodiscard;C4834;C4858"
  )

  # MSVC finds the standard library and Windows SDK through the environment a developer
  # prompt (or an IDE) sets up, and `ctest` may be run from a shell without it. Give the
  # test the environment the build was configured with, so the compile gets as far as the
  # ignored result. The values are cached because a build can re-run CMake from a shell
  # that doesn't have them either.
  if (MSVC)
    foreach (ltb_vlk_env_var INCLUDE LIB LIBPATH)
      if (DEFINED ENV{${ltb_vlk_env_var}})
        set(
          LTB_VLK_MSVC_ENV_${ltb_vlk_env_var}
          "$ENV{${ltb_vlk_env_var}}"
          CACHE INTERNAL
          "${ltb_vlk_env_var} from the environment the build was configured in"
        )
      endif ()
      if (LTB_VLK_MSVC_ENV_${ltb_vlk_env_var})
        # The value is a `;` separated list, and so is the ENVIRONMENT property.
        string(REPLACE ";" "\\;" ltb_vlk_env_value "${LTB_VLK_MSVC_ENV_${ltb_vlk_env_var}}")
        set_property(
          TEST
          ResultTests.IgnoredResultDoesNotCompile
          APPEND
          PROPERTY
          ENVIRONMENT
          "${ltb_vlk_env_var}=${ltb_vlk_env_value}"
        )
      endif ()
    endforeach ()
  endif ()
endif ()
