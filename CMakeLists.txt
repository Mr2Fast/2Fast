cmake_minimum_required(VERSION 3.24)
project(Veyron VERSION 0.4.4 LANGUAGES CXX)

if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT CMAKE_CXX_COMPILER_ARCHITECTURE_ID STREQUAL "x64")
    message(FATAL_ERROR "Veyron requires Windows x64. Configure Visual Studio with -A x64.")
endif()

set(VEYRON_VISE_ABI_MAJOR 1)
set(VEYRON_VISE_ABI_MINOR 10)
set(VEYRON_GAME_BUILD "1.0.2.1")

include(FetchContent)
set(VISE_SDK_ARCHIVE
    "https://github.com/letilav0/VISE/releases/download/v0.9.5/VISE-Developer-SDK-0.9.5-windows-x64.zip"
    CACHE STRING "Release URL or absolute path to the VISE v0.9.5 SDK zip")
if(IS_ABSOLUTE "${VISE_SDK_ARCHIVE}")
    file(TO_CMAKE_PATH "${VISE_SDK_ARCHIVE}" VISE_SDK_ARCHIVE)
endif()
FetchContent_Declare(vise_sdk
    URL "${VISE_SDK_ARCHIVE}"
    URL_HASH SHA256=0674fa531d03b715aa6a40cbfb113e13b130512e11880f3351b76a97e9bae6f8
)
FetchContent_MakeAvailable(vise_sdk)
find_package(VISE 0.1.0 EXACT CONFIG REQUIRED PATHS "${vise_sdk_SOURCE_DIR}" NO_DEFAULT_PATH)

add_library(veyron_common INTERFACE)
target_include_directories(veyron_common INTERFACE src)
target_compile_features(veyron_common INTERFACE cxx_std_20)
target_compile_definitions(veyron_common INTERFACE WIN32_LEAN_AND_MEAN NOMINMAX)
if(MSVC)
    target_compile_options(veyron_common INTERFACE /W4 /permissive-)
endif()

add_library(veyron_input STATIC
    src/input/dualsense.cpp
    src/input/navigation.cpp
)
target_link_libraries(veyron_input PUBLIC veyron_common)

include(cmake/embed.cmake)
veyron_embed("${CMAKE_CURRENT_BINARY_DIR}/generated/fonts.cpp" "menu/render/text/fonts.hpp" "veyron::ui::fonts"
    "oswald=${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/oswald/oswald-latin-wght-normal.woff2"
    "outfit=${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/outfit/outfit-latin-wght-normal.woff2"
)
veyron_embed("${CMAKE_CURRENT_BINARY_DIR}/generated/images.cpp" "menu/render/images.hpp" "veyron::ui::images"
    "banner=${CMAKE_CURRENT_SOURCE_DIR}/assets/branding/banner-header.jpg"
)

add_library(veyron_catalog STATIC
    src/gameplay/vehicle/catalog/search.cpp
    src/gameplay/vehicle/catalog/vehicles.cpp
)
target_link_libraries(veyron_catalog PUBLIC veyron_common)

add_library(veyron_update STATIC
    src/update/http.cpp
    src/update/install.cpp
    src/update/json.cpp
    src/update/release.cpp
    src/update/updater.cpp
)
target_link_libraries(veyron_update PUBLIC veyron_common PRIVATE winhttp bcrypt)

add_library(veyron_ttpf STATIC src/third_party/ttpf/ttpf.cpp)
target_link_libraries(veyron_ttpf PUBLIC veyron_common)

add_library(veyron_preview STATIC
    src/preview/cache.cpp
    src/preview/canvas.cpp
    src/preview/store/locate.cpp
    src/preview/store/store.cpp
)
target_link_libraries(veyron_preview PUBLIC veyron_common vise::sdk_cpp PRIVATE veyron_ttpf)

add_library(veyron_menu STATIC
    src/menu/menu.cpp
    src/menu/model/navigator.cpp
    src/menu/overlay.cpp
    src/menu/pages/controls.cpp
    src/menu/pages/home.cpp
    src/menu/pages/pages.cpp
    src/menu/pages/player.cpp
    src/menu/pages/settings.cpp
    src/menu/pages/teleport.cpp
    src/menu/pages/update.cpp
    src/menu/pages/vehicle/browse.cpp
    src/menu/pages/vehicle/garage.cpp
    src/menu/pages/vehicle/options.cpp
    src/menu/pages/vehicle/search.cpp
    src/menu/pages/vehicle/spawn.cpp
    src/menu/pages/vehicle/vehicle.cpp
    src/menu/pages/world.cpp
    src/menu/render/banner.cpp
    src/menu/render/banner_image.cpp
    src/menu/render/card.cpp
    src/menu/render/symbols.cpp
    src/menu/render/text/rasterizer.cpp
    src/menu/render/text/typesetter.cpp
    src/menu/render/tools.cpp
    "${CMAKE_CURRENT_BINARY_DIR}/generated/fonts.cpp"
    "${CMAKE_CURRENT_BINARY_DIR}/generated/images.cpp"
)
target_link_libraries(veyron_menu PUBLIC veyron_input veyron_catalog veyron_preview vise::sdk_cpp PRIVATE gdiplus d2d1 dwrite shlwapi)

add_library(veyron_gameplay STATIC
    src/gameplay/law/heat.cpp
    src/gameplay/toggles.cpp
    src/gameplay/tools.cpp
    src/gameplay/travel/teleport.cpp
    src/gameplay/vehicle/spawn/spawner.cpp
)
target_link_libraries(veyron_gameplay PUBLIC veyron_catalog vise::sdk_cpp)

add_library(veyron_settings STATIC src/settings/preferences.cpp)
target_link_libraries(veyron_settings PUBLIC veyron_catalog vise::sdk_cpp)

add_library(veyron_core OBJECT src/vise/plugin.cpp)
target_link_libraries(veyron_core PUBLIC veyron_menu veyron_gameplay veyron_settings veyron_update)
target_compile_definitions(veyron_core PRIVATE VEYRON_VERSION="${PROJECT_VERSION}"
    VEYRON_VISE_ABI_MAJOR=${VEYRON_VISE_ABI_MAJOR} VEYRON_VISE_ABI_MINOR=${VEYRON_VISE_ABI_MINOR}
    VEYRON_VISE_ABI="${VEYRON_VISE_ABI_MAJOR}.${VEYRON_VISE_ABI_MINOR}" VEYRON_GAME_BUILD="${VEYRON_GAME_BUILD}")

add_library(veyron_windows STATIC
    src/input/windows/dualsense_reader.cpp
    src/input/windows/gamepad.cpp
    src/platform/windows.cpp
)
target_link_libraries(veyron_windows PUBLIC veyron_input PRIVATE user32 xinput9_1_0)

add_library(Veyron MODULE src/vise/buttons.cpp)
target_link_libraries(Veyron PRIVATE veyron_core veyron_windows)
set_target_properties(Veyron PROPERTIES PREFIX "" SUFFIX ".asi")

include(CTest)
if(BUILD_TESTING)
    add_test(NAME sdk_host COMMAND "${vise_sdk_SOURCE_DIR}/bin/vise-sdk-host.exe" "$<TARGET_FILE:Veyron>")
    set_tests_properties(sdk_host PROPERTIES PASS_REGULAR_EXPRESSION
        "Veyron: offline host.*Veyron: offline tick received.*Veyron: shutdown.*VISE SDK host finished")

    add_executable(callback_tests tests/integration/callbacks.cpp)
    target_link_libraries(callback_tests PRIVATE veyron_core)
    add_test(NAME callbacks COMMAND callback_tests)

    add_executable(gameplay_tests tests/gameplay/tools.cpp)
    target_link_libraries(gameplay_tests PRIVATE veyron_gameplay)
    add_test(NAME gameplay COMMAND gameplay_tests)

    add_executable(toggle_tests tests/gameplay/toggles.cpp)
    target_link_libraries(toggle_tests PRIVATE veyron_gameplay)
    add_test(NAME toggles COMMAND toggle_tests)

    add_executable(teleport_tests tests/gameplay/teleport.cpp)
    target_link_libraries(teleport_tests PRIVATE veyron_gameplay)
    add_test(NAME teleport COMMAND teleport_tests)

    add_executable(heat_tests tests/gameplay/heat.cpp)
    target_link_libraries(heat_tests PRIVATE veyron_gameplay)
    add_test(NAME heat COMMAND heat_tests)

    add_executable(dualsense_tests tests/input/dualsense.cpp)
    target_link_libraries(dualsense_tests PRIVATE veyron_input)
    add_test(NAME dualsense COMMAND dualsense_tests)

    add_executable(catalog_tests tests/gameplay/vehicle/catalog.cpp)
    target_link_libraries(catalog_tests PRIVATE veyron_settings)
    add_test(NAME catalog COMMAND catalog_tests)

    add_executable(spawn_tests tests/gameplay/vehicle/spawn.cpp)
    target_link_libraries(spawn_tests PRIVATE veyron_gameplay)
    add_test(NAME spawn COMMAND spawn_tests)

    add_executable(navigation_tests tests/menu/navigation.cpp)
    target_link_libraries(navigation_tests PRIVATE veyron_menu)
    add_test(NAME navigation COMMAND navigation_tests)

    add_executable(preview_tests tests/preview/cache.cpp)
    target_link_libraries(preview_tests PRIVATE veyron_preview veyron_catalog)
    add_test(NAME preview COMMAND preview_tests)

    add_executable(update_tests tests/update/update.cpp)
    target_link_libraries(update_tests PRIVATE veyron_update)
    add_test(NAME update COMMAND update_tests)

    add_executable(update_live EXCLUDE_FROM_ALL tests/update/live.cpp)
    target_link_libraries(update_live PRIVATE veyron_update)

    add_executable(layout_tests tests/menu/layout.cpp)
    target_link_libraries(layout_tests PRIVATE veyron_menu gdiplus)
    add_test(NAME layout COMMAND layout_tests)

    add_executable(dualsense_device EXCLUDE_FROM_ALL tests/hardware/dualsense_device.cpp)
    target_link_libraries(dualsense_device PRIVATE veyron_windows)
endif()
