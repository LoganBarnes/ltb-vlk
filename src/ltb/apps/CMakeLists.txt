# ##############################################################################
# A Logan Thomas Barnes project
# ##############################################################################
# Builds `<directory>-app` from the sources in `directory`. Underscores in the directory's
# name become hyphens in the app's (`ray_tracing` builds `ray-tracing-app`).
function(ltb_make_app directory)
  string(REPLACE "_" "-" app_name ${directory})
  file(
    GLOB_RECURSE
    ${directory}_app_SOURCE
    LIST_DIRECTORIES
    false
    CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_LIST_DIR}/${directory}/*.cpp
  )

  add_executable(
    ${app_name}-app
    ${${directory}_app_SOURCE}
  )
  target_link_libraries(
    ${app_name}-app
    PRIVATE
    LtbVlk::LtbVlk
    LtbVlk::warnings
  )
endfunction()

ltb_make_app(api)
ltb_make_app(headless)
ltb_make_app(objs)
ltb_make_app(particles)
ltb_make_app(particles2)

# Shares rendered output between processes (needs an ipc::Channel and vlk::SharedImage backend).
if (CMAKE_SYSTEM_NAME STREQUAL "Linux" OR WIN32 OR APPLE)
  ltb_make_app(share)
endif ()

# Traces rays with the Vulkan ray tracing extensions (LTB_VLK_BUILD_RAY_TRACING).
if (TARGET LtbVlk::RayTracing)
  ltb_make_app(ray_tracing)
  target_link_libraries(
    ray-tracing-app
    PRIVATE
    LtbVlk::RayTracing
  )
endif ()

if (TARGET ltb_ogl::loader)
  ltb_make_app(raw)
  target_link_libraries(
    raw-app
    PRIVATE
    ltb_ogl::loader
  )
endif ()
