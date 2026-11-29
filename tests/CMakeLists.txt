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
    # cam::Camera2d needs ImGui.
    list(FILTER ${directory}_TEST_SOURCES EXCLUDE REGEX "/ltb/cam/")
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
endif ()
