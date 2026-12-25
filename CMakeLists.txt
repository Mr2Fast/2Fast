cmake_minimum_required(VERSION 3.24)
project(2Fast VERSION 0.5.1 LANGUAGES CXX)

if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT CMAKE_CXX_COMPILER_ARCHITECTURE_ID STREQUAL "x64")
    message(FATAL_ERROR "2Fast requires Windows x64. Configure Visual Studio with -A x64.")
endif()

set(FAST_VISE_ABI_MAJOR 1)
set(FAST_VISE_ABI_MINOR 10)
set(FAST_GAME_BUILD "1.0.2.1")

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

add_library(fast_common INTERFACE)
target_include_directories(fast_common INTERFACE src)
target_compile_features(fast_common INTERFACE cxx_std_20)
target_compile_definitions(fast_common INTERFACE WIN32_LEAN_AND_MEAN NOMINMAX)
if(MSVC)
    target_compile_options(fast_common INTERFACE /W4 /permissive-)
endif()

add_library(fast_input STATIC
    src/input/dualsense.cpp
    src/input/navigation.cpp
)
target_link_libraries(fast_input PUBLIC fast_common)

include(cmake/embed.cmake)
fast_embed("${CMAKE_CURRENT_BINARY_DIR}/generated/fonts.cpp" "menu/render/text/fonts.hpp" "fast::ui::fonts"
    "display=${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/chakra-petch/chakra-petch-latin-700-normal.woff2"
    "body=${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/inter/inter-latin-wght-normal.woff2"
    "wordmark=${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/pricedown/pricedown.ttf"
)
fast_embed("${CMAKE_CURRENT_BINARY_DIR}/generated/images.cpp" "menu/render/images.hpp" "fast::ui::images"
    "banner=${CMAKE_CURRENT_SOURCE_DIR}/assets/branding/banner-header.jpg"
)

add_library(fast_catalog STATIC
    src/gameplay/loadout/catalog.cpp
    src/gameplay/vehicle/catalog/search.cpp
    src/gameplay/vehicle/catalog/vehicles.cpp
)
target_link_libraries(fast_catalog PUBLIC fast_common)

add_library(fast_update STATIC
    src/update/http.cpp
    src/update/install.cpp
    src/update/json.cpp
    src/update/release.cpp
    src/update/updater.cpp
)
target_link_libraries(fast_update PUBLIC fast_common PRIVATE winhttp bcrypt)

add_library(fast_ttpf STATIC src/third_party/ttpf/ttpf.cpp)
target_link_libraries(fast_ttpf PUBLIC fast_common)

add_library(fast_preview STATIC
    src/preview/cache.cpp
    src/preview/canvas.cpp
    src/preview/store/locate.cpp
    src/preview/store/store.cpp
)
target_link_libraries(fast_preview PUBLIC fast_common vise::sdk_cpp PRIVATE fast_ttpf)

add_library(fast_menu STATIC
    src/menu/menu.cpp
    src/menu/model/navigator.cpp
    src/menu/overlay.cpp
    src/menu/pages/aim.cpp
    src/menu/pages/controls.cpp
    src/menu/pages/esp.cpp
    src/menu/pages/home.cpp
    src/menu/pages/loadout.cpp
    src/menu/pages/pages.cpp
    src/menu/pages/player.cpp
    src/menu/pages/online.cpp
    src/menu/pages/server.cpp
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
    src/menu/render/esp.cpp
    src/menu/render/symbols.cpp
    src/menu/render/text/rasterizer.cpp
    src/menu/render/text/typesetter.cpp
    src/menu/render/tools.cpp
    "${CMAKE_CURRENT_BINARY_DIR}/generated/fonts.cpp"
    "${CMAKE_CURRENT_BINARY_DIR}/generated/images.cpp"
)
target_link_libraries(fast_menu PUBLIC fast_input fast_catalog fast_preview vise::sdk_cpp PRIVATE gdiplus d2d1 dwrite shlwapi)

add_library(fast_gameplay STATIC
    src/gameplay/aim/aimbot.cpp
    src/gameplay/dump/dump.cpp
    src/gameplay/law/heat.cpp
    src/gameplay/loadout/giver.cpp
    src/gameplay/online/pools.cpp
    src/gameplay/online/players.cpp
    src/gameplay/toggles.cpp
    src/gameplay/tools.cpp
    src/gameplay/travel/teleport.cpp
    src/gameplay/vehicle/spawn/spawner.cpp
)
target_link_libraries(fast_gameplay PUBLIC fast_catalog vise::sdk_cpp)

add_library(fast_settings STATIC src/settings/preferences.cpp)
target_link_libraries(fast_settings PUBLIC fast_catalog vise::sdk_cpp)

add_library(fast_core OBJECT src/vise/plugin.cpp)
target_link_libraries(fast_core PUBLIC fast_menu fast_gameplay fast_settings fast_update)
target_compile_definitions(fast_core PRIVATE FAST_VERSION="${PROJECT_VERSION}"
    FAST_VISE_ABI_MAJOR=${FAST_VISE_ABI_MAJOR} FAST_VISE_ABI_MINOR=${FAST_VISE_ABI_MINOR}
    FAST_VISE_ABI="${FAST_VISE_ABI_MAJOR}.${FAST_VISE_ABI_MINOR}" FAST_GAME_BUILD="${FAST_GAME_BUILD}")

add_library(fast_windows STATIC
    src/input/windows/dualsense_reader.cpp
    src/input/windows/gamepad.cpp
    src/platform/windows.cpp
)
target_link_libraries(fast_windows PUBLIC fast_input PRIVATE user32 xinput9_1_0)

add_library(Fast MODULE src/vise/buttons.cpp)
target_link_libraries(Fast PRIVATE fast_core fast_windows)
set_target_properties(Fast PROPERTIES PREFIX "" OUTPUT_NAME "2Fast" SUFFIX ".asi")

# Standalone self-host DLL. Implements our own vise_host_api_v1 (no VISE host in
# process), reuses fast_core (menu/gameplay) + fast_windows, and adds the
# self-host worker thread and the CPU-framebuffer overlay renderer. Injected
# mid-game by 2FastLoader.exe via CreateRemoteThread(LoadLibraryW).
add_library(fast_selfhost MODULE
    src/vise/selfhost.cpp
    src/vise/renderer.cpp
    src/vise/buttons.cpp
)
target_link_libraries(fast_selfhost PRIVATE fast_core fast_windows user32 gdi32)
target_compile_definitions(fast_selfhost PRIVATE FAST_VERSION="${PROJECT_VERSION}"
    FAST_VISE_ABI_MAJOR=${FAST_VISE_ABI_MAJOR} FAST_VISE_ABI_MINOR=${FAST_VISE_ABI_MINOR}
    FAST_VISE_ABI="${FAST_VISE_ABI_MAJOR}.${FAST_VISE_ABI_MINOR}" FAST_GAME_BUILD="${FAST_GAME_BUILD}")
set_target_properties(fast_selfhost PROPERTIES PREFIX "" OUTPUT_NAME "2Fast" SUFFIX ".dll")
if(MSVC)
    target_link_options(fast_selfhost PRIVATE "/MAP:$<TARGET_FILE_DIR:fast_selfhost>/2Fast.map")
endif()

# Standalone on-demand injector. Pure Win32, no VISE SDK linkage; talks to the
# running game by resolving vise_core.dll exports and calling them remotely.
add_executable(fast_loader src/loader/loader.cpp)
target_compile_features(fast_loader PRIVATE cxx_std_20)
target_compile_definitions(fast_loader PRIVATE
    WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
if(MSVC)
    target_compile_options(fast_loader PRIVATE /W4 /permissive-)
    set_target_properties(fast_loader PROPERTIES
        MSVC_RUNTIME_LIBRARY "MultiThreaded"   # /MT: static CRT, self-contained
        OUTPUT_NAME "2FastLoader")
endif()

# Embed the freshly built plugin into the loader as an RCDATA resource so the
# loader exe carries everything: it prefers a 2Fast.dll beside itself and falls
# back to the embedded copy (extracted to %TEMP%\2Fast) when none is present.
if(MSVC)
    set(FAST_LOADER_RC "${CMAKE_CURRENT_BINARY_DIR}/generated/dll.rc")
    add_custom_command(
        OUTPUT "${FAST_LOADER_RC}"
        COMMAND ${CMAKE_COMMAND}
            -DDLL_PATH=$<TARGET_FILE:fast_selfhost>
            -DRC_OUT=${FAST_LOADER_RC}
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/write_dll_rc.cmake"
        COMMENT "Generating embedded DLL resource script"
        VERBATIM)
    target_sources(fast_loader PRIVATE "${FAST_LOADER_RC}")
    set_source_files_properties("${FAST_LOADER_RC}" PROPERTIES LANGUAGE RC GENERATED TRUE)
    add_dependencies(fast_loader fast_selfhost)
endif()

# Optional deploy: stage the plugin for on-demand loading + drop the loader next
# to vise_core.dll. Point FAST_RELEASE_ROOT at the VISE release root to enable.
set(FAST_RELEASE_ROOT "" CACHE PATH "Deploy 2Fast.asi + 2FastLoader.exe into this VISE release root")
if(FAST_RELEASE_ROOT)
    add_custom_command(TARGET Fast POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${FAST_RELEASE_ROOT}/plugins/.disabled"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:Fast>"
                "${FAST_RELEASE_ROOT}/plugins/.disabled/2Fast.asi")
    add_custom_command(TARGET fast_loader POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:fast_loader>"
                "${FAST_RELEASE_ROOT}/2FastLoader.exe")
endif()

include(CTest)
if(BUILD_TESTING)
    add_test(NAME sdk_host COMMAND "${vise_sdk_SOURCE_DIR}/bin/vise-sdk-host.exe" "$<TARGET_FILE:Fast>")
    set_tests_properties(sdk_host PROPERTIES PASS_REGULAR_EXPRESSION
        "2Fast: offline host.*2Fast: offline tick received.*2Fast: shutdown.*VISE SDK host finished")

    add_executable(callback_tests tests/integration/callbacks.cpp)
    target_link_libraries(callback_tests PRIVATE fast_core)
    add_test(NAME callbacks COMMAND callback_tests)

    add_executable(gameplay_tests tests/gameplay/tools.cpp)
    target_link_libraries(gameplay_tests PRIVATE fast_gameplay)
    add_test(NAME gameplay COMMAND gameplay_tests)

    add_executable(toggle_tests tests/gameplay/toggles.cpp)
    target_link_libraries(toggle_tests PRIVATE fast_gameplay)
    add_test(NAME toggles COMMAND toggle_tests)

    add_executable(teleport_tests tests/gameplay/teleport.cpp)
    target_link_libraries(teleport_tests PRIVATE fast_gameplay)
    add_test(NAME teleport COMMAND teleport_tests)

    add_executable(heat_tests tests/gameplay/heat.cpp)
    target_link_libraries(heat_tests PRIVATE fast_gameplay)
    add_test(NAME heat COMMAND heat_tests)

    add_executable(online_tests tests/gameplay/online.cpp)
    target_link_libraries(online_tests PRIVATE fast_gameplay)
    add_test(NAME online COMMAND online_tests)

    add_executable(dualsense_tests tests/input/dualsense.cpp)
    target_link_libraries(dualsense_tests PRIVATE fast_input)
    add_test(NAME dualsense COMMAND dualsense_tests)

    add_executable(catalog_tests tests/gameplay/vehicle/catalog.cpp)
    target_link_libraries(catalog_tests PRIVATE fast_settings)
    add_test(NAME catalog COMMAND catalog_tests)

    add_executable(spawn_tests tests/gameplay/vehicle/spawn.cpp)
    target_link_libraries(spawn_tests PRIVATE fast_gameplay)
    add_test(NAME spawn COMMAND spawn_tests)

    add_executable(vehicle_shim_tests tests/vise/vehicle_create.cpp)
    target_link_libraries(vehicle_shim_tests PRIVATE fast_common)
    add_test(NAME vehicle_shim COMMAND vehicle_shim_tests)

    add_executable(loadout_tests tests/gameplay/loadout.cpp)
    target_link_libraries(loadout_tests PRIVATE fast_gameplay)
    add_test(NAME loadout COMMAND loadout_tests)

    add_executable(navigation_tests tests/menu/navigation.cpp)
    target_link_libraries(navigation_tests PRIVATE fast_menu)
    add_test(NAME navigation COMMAND navigation_tests)

    add_executable(preview_tests tests/preview/cache.cpp)
    target_link_libraries(preview_tests PRIVATE fast_preview fast_catalog)
    add_test(NAME preview COMMAND preview_tests)

    add_executable(update_tests tests/update/update.cpp)
    target_link_libraries(update_tests PRIVATE fast_update)
    add_test(NAME update COMMAND update_tests)

    add_executable(update_live EXCLUDE_FROM_ALL tests/update/live.cpp)
    target_link_libraries(update_live PRIVATE fast_update)

    add_executable(layout_tests tests/menu/layout.cpp)
    target_link_libraries(layout_tests PRIVATE fast_menu gdiplus)
    add_test(NAME layout COMMAND layout_tests)

    add_executable(dualsense_device EXCLUDE_FROM_ALL tests/hardware/dualsense_device.cpp)
    target_link_libraries(dualsense_device PRIVATE fast_windows)
endif()
