// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
#pragma once

// Included by every header that needs ImGui. LTB_VLK_HAS_GUI is defined by the LtbVlk
// CMake target when LTB_VLK_BUILD_GUI is ON.
#if !defined( LTB_VLK_HAS_GUI )
#error "This header needs the ImGui integration: configure ltb-vlk with LTB_VLK_BUILD_GUI=ON."
#endif
