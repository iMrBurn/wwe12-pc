# iOS version of the game (included by CMakeLists.txt only if IOS; built by docs/ios/ios-port.yml).
# An executable (not a library like Android): SDL owns UIApplicationMain, main() is SDL_main
# (SDK patch in the workflow). Like cmake/android.cmake, nothing PC-only is touched: what is
# specific to the phone is here or behind WWE12_IOS in the sources.

# Files only useful on the PC (Windows crash traces by dbghelp, RenderDoc / memory-scan test
# tools, the D3D census) leave the target; src/ios/wwe12_ios.cpp replaces what they provided.
get_target_property(_wwe12_sources wwe12 SOURCES)
list(FILTER _wwe12_sources EXCLUDE REGEX
    "/(crash_trace|wwe12_memscan|wwe12_autocap|d3d_census|wwe12_benchmark)\\.cpp$")
set_property(TARGET wwe12 PROPERTY SOURCES ${_wwe12_sources})
target_sources(wwe12 PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/ios/wwe12_ios.cpp")
# The PC's built-in benchmark (Windows timers, cpuid, relaunch of the exe) is not built here: the same
# empty versions as Android keep the remote pad and the frame statistics linking.
target_sources(wwe12 PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/android/wwe12_benchmark_stub.cpp")
# On-screen controller (UIKit view over the game, virtual SDL gamepad).
target_sources(wwe12 PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/ios/wwe12_touch_ios.mm")
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/src/ios/wwe12_touch_ios.mm" PROPERTIES COMPILE_FLAGS "-fobjc-arc")
# Launcher shown before the game (Play / Install / DLC), adapted from Ke619's SvR 2011 iOS port (MIT).
target_sources(wwe12 PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/ios/wwe12_launcher_ios.mm")
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/src/ios/wwe12_launcher_ios.mm" PROPERTIES COMPILE_FLAGS "-fobjc-arc"
    # The launcher's look is the Android app's: its font and pictures, put in the executable (ios_ui.h).
    COMPILE_DEFINITIONS "WWE12_ART_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/../android/game/art\""
    OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../android/game/art/Anton-Regular.ttf;${CMAKE_CURRENT_SOURCE_DIR}/../android/game/art/flames.jpg;${CMAKE_CURRENT_SOURCE_DIR}/../android/game/art/logo.png")
target_link_libraries(wwe12 PRIVATE "-framework CoreText" "-framework AVFoundation" "-framework Metal")
target_link_libraries(wwe12 PRIVATE "-framework UIKit" "-framework QuartzCore" "-framework CoreGraphics"
    "-framework UniformTypeIdentifiers")
target_compile_definitions(wwe12 PRIVATE WWE12_IOS=1)

# The stand-in for <windows.h> and the MSVC runtime functions are the Android ones (the header
# accepts WWE12_IOS, see the workflow), shared so there is one copy to keep.
target_include_directories(wwe12 BEFORE PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/android/compat"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/android")

# The SDK is built from source here (PC and Android link the installed one, which ships the headers):
# the Dear ImGui headers that rex/ui/style.h and wwe12_display.cpp include.
target_include_directories(wwe12 PRIVATE "${REXSDK_DIR}/thirdparty/imgui")
target_compile_options(wwe12 PRIVATE
    "$<$<COMPILE_LANGUAGE:CXX>:SHELL:-include ${CMAKE_CURRENT_SOURCE_DIR}/src/android/compat/wwe12_crt_compat.h>")

# encoding.cpp converts texts with iconv (libiconv ships with the iOS SDK, not linked by default).
target_link_libraries(wwe12 PRIVATE iconv)

# After a match the instant replay can freeze the game, the victory scene never comes (the same
# bug as on Android, seen on the iPhone 2026-11-01): the replay is off by default there, so it is
# here (android/wwe12_replay.cpp: the game's own switch set to 0 at startup).
target_sources(wwe12 PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/android/wwe12_replay.cpp")

# The PC exe's resources (PlayStation button icons, WWE '13's I Quit / Special Guest Referee data) put in
# the executable, as Android puts them in its library: same game as on PC (compat/windows.h reads them
# through FindResourceW; without this the link fails on Wwe12AndroidResource).
target_sources(wwe12 PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/android/wwe12_resources.cpp")
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/src/android/wwe12_resources.cpp" PROPERTIES
    COMPILE_DEFINITIONS "WWE12_RES_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/res\""
    OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/res/ps3_buttons.bin;${CMAKE_CURRENT_SOURCE_DIR}/res/iquit13.bin;${CMAKE_CURRENT_SOURCE_DIR}/res/ecw_svr11.bin;${CMAKE_CURRENT_SOURCE_DIR}/res/mitb_2k25.bin;${CMAKE_CURRENT_SOURCE_DIR}/res/cashin_2k25.bin;${CMAKE_CURRENT_SOURCE_DIR}/res/pipelines_seed.w12p;${CMAKE_CURRENT_SOURCE_DIR}/res/declarations_seed.w12d")
