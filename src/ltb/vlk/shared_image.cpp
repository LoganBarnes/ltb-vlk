// ///////////////////////////////////////////////////////////////////////////////////////
// A Logan Thomas Barnes project
// ///////////////////////////////////////////////////////////////////////////////////////
// SharedImage for platforms that share memory with Vulkan external memory handles (Linux
// and Windows). The platform-specific parts are in shared_image_<platform>.cpp, behind
// shared_image_backend.hpp. macOS is in shared_image_metal.cpp.
#include "ltb/vlk/shared_image.hpp"

#if defined( __linux__ ) || defined( _WIN32 )

// project
#include "shared_image_backend.hpp"
#include "ltb/vlk/check.hpp"
#include "ltb/vlk/device.hpp"
#include "ltb/vlk/physical_device.hpp"

namespace ltb::vlk
{
namespace
{

auto const handle_type = detail::external_memory_handle_type( );

auto image_settings( SharedImageSettings const& settings ) -> ImageSettings
{
    return {
        .extent                       = { settings.extent.width, settings.extent.height, 1U },
        .format                       = settings.format,
        .usage                        = settings.usage,
        .external_memory_handle_types = handle_type,
    };
}

auto check_settings( SharedImageSettings const& settings ) -> utils::Result< void >
{
    LTB_CHECK_VALID(
        ( settings.extent.width > 0U ) && ( settings.extent.height > 0U ),
        "SharedImageSettings::extent can't be 0 pixels wide or high"
    );
    LTB_CHECK_VALID(
        vk::Format::eUndefined != settings.format,
        "SharedImageSettings::format has to be set"
    );
    LTB_CHECK_VALID(
        static_cast< bool >( settings.usage ),
        "SharedImageSettings::usage has to say how the image will be used"
    );
    return utils::success( );
}

} // namespace

auto shared_image_device_extensions( ) -> std::vector< char const* >
{
    return detail::external_memory_device_extensions( );
}

SharedImage::SharedImage( Image image, DeviceMemory memory, SharedImageInfo const info )
    : image_( std::move( image ) )
    , memory_( std::move( memory ) )
    , info_( info )
{
}

auto SharedImage::create( Device const& device, SharedImageSettings const settings )
    -> utils::Result< SharedImage >
{
    LTB_CHECK( check_settings( settings ) );

    LTB_CHECK( auto image, Image::create( device, image_settings( settings ) ) );

    auto const requirements = image.memory_requirements( );
    LTB_CHECK(
        auto const memory_type_index,
        device.physical_device( )
            .find_memory_type_index( { requirements }, vk::MemoryPropertyFlagBits::eDeviceLocal )
    );

    // A dedicated allocation, since some drivers require one for shared image memory
    // and both sides have to agree.
    LTB_CHECK(
        auto memory,
        DeviceMemory::create(
            device,
            {
                .allocation_size     = requirements.size,
                .memory_type_index   = memory_type_index,
                .export_handle_types = handle_type,
                .dedicated_image     = image.get( ),
            }
        )
    );

    VK_CHECK( device.get( ).bindImageMemory( image.get( ), memory.get( ), 0U ) );

    return SharedImage{
        std::move( image ),
        std::move( memory ),
        SharedImageInfo{
            .settings          = settings,
            .memory_type_index = memory_type_index,
            .allocation_size   = requirements.size,
        },
    };
}

auto SharedImage::import(
    Device const&          device,
    SharedImageInfo const& info,
    ipc::NativeHandle      handle
) -> utils::Result< SharedImage >
{
    LTB_CHECK_VALID(
        handle.is_valid( ),
        "the handle is empty. It has to be the one the exporter's export_handle() returned"
    );
    LTB_CHECK( check_settings( info.settings ) );

    // Identical settings to the exporter's image, so the memory's layout matches.
    LTB_CHECK( auto image, Image::create( device, image_settings( info.settings ) ) );

    auto const requirements = image.memory_requirements( );
    LTB_CHECK_VALID(
        ( requirements.memoryTypeBits >> info.memory_type_index ) & 1U,
        "the exported memory type can't be used for this image"
    );
    LTB_CHECK_VALID( requirements.size <= info.allocation_size );

    LTB_CHECK(
        auto memory,
        detail::import_memory(
            device,
            {
                .allocation_size   = info.allocation_size,
                .memory_type_index = info.memory_type_index,
                .dedicated_image   = image.get( ),
            },
            handle
        )
    );

    VK_CHECK( device.get( ).bindImageMemory( image.get( ), memory.get( ), 0U ) );

    return SharedImage{ std::move( image ), std::move( memory ), info };
}

auto SharedImage::export_handle( ) const -> utils::Result< ipc::NativeHandle >
{
    return detail::export_memory( memory_ );
}

auto SharedImage::info( ) const -> SharedImageInfo const&
{
    return info_;
}

auto SharedImage::image( ) const -> Image const&
{
    return image_;
}

auto SharedImage::image( ) -> Image&
{
    return image_;
}

} // namespace ltb::vlk

#endif // defined( __linux__ ) || defined( _WIN32 )
