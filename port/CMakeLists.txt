# wwe12 - ReXGlue Recompiled Project
#
# SDK boilerplate lives in generated/rexglue.cmake.

cmake_minimum_required(VERSION 3.25)
project(wwe12 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Numéro de version du portage : fichier VERSION à la racine du dépôt (lu aussi par
# tools/package.ps1). Écrit dans le journal au démarrage.
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/../VERSION" WWE12_VERSION LIMIT_COUNT 1)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../VERSION")
add_compile_definitions(WWE12_VERSION="${WWE12_VERSION}")

# Android: code traduit à part (ancien réglage, avant la 2.0), voir docs/android_generated_separe_2_0.md.
if(ANDROID AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/generated_android/rexglue.cmake")
    message(STATUS "Android : code généré = generated_android (ancien réglage)")
    include(generated_android/rexglue.cmake)
else()
    include(generated/rexglue.cmake)
endif()

# Sources
set(WWE12_SOURCES
    src/main.cpp
    src/wwe12_dlc.cpp
    src/wwe12_disc.cpp
    src/wwe12_saves.cpp
)

# Recensement des appels à la bibliothèque D3D (identification des fonctions pour le rendu
# natif) : génère src/d3d_census.cpp avec tools/gen_d3d_census.py, puis -DWWE12_D3D_CENSUS=ON.
option(WWE12_D3D_CENSUS "Compter les appels aux fonctions D3D de la XDK (d3d_census.csv)" OFF)
# Rendu natif (cmake/native_renderer.cmake) : ses crochets remplacent les mêmes fonctions D3D
# que le recensement, les deux options sont donc exclusives.
# Activé par défaut : c'est la version principale. OFF revient à l'émulation du GPU Xenos.
option(WWE12_NATIVE_RENDERER "Dessiner via plume (Vulkan) au lieu d'émuler le GPU Xenos" ON)
if(WWE12_NATIVE_RENDERER AND WWE12_D3D_CENSUS)
    message(FATAL_ERROR "WWE12_NATIVE_RENDERER et WWE12_D3D_CENSUS crochètent les mêmes fonctions")
endif()
if(WWE12_D3D_CENSUS)
    list(APPEND WWE12_SOURCES src/d3d_census.cpp)
endif()
# Icône et informations de fichier de l'exe (Propriétés > Détails), numéro tiré de VERSION.
if(WIN32)
    string(REGEX MATCH "^([0-9]+)\\.([0-9]+)\\.([0-9]+)" _ver "${WWE12_VERSION}")
    set(WWE12_VERSION_MAJOR ${CMAKE_MATCH_1})
    set(WWE12_VERSION_MINOR ${CMAKE_MATCH_2})
    set(WWE12_VERSION_PATCH ${CMAKE_MATCH_3})
    set(WWE12_RES_DIR "${CMAKE_CURRENT_SOURCE_DIR}/res")
    configure_file(res/wwe12.rc.in "${CMAKE_CURRENT_BINARY_DIR}/wwe12.rc" @ONLY)
    list(APPEND WWE12_SOURCES "${CMAKE_CURRENT_BINARY_DIR}/wwe12.rc")
    set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/wwe12.rc" PROPERTIES
        OBJECT_DEPENDS "${WWE12_RES_DIR}/wwe12.ico;${WWE12_RES_DIR}/ps3_buttons.bin;${WWE12_RES_DIR}/iquit13.bin;${WWE12_RES_DIR}/ecw_svr11.bin;${WWE12_RES_DIR}/mitb_2k25.bin;${WWE12_RES_DIR}/cashin_2k25.bin;${WWE12_RES_DIR}/chamber_2k19.bin")
endif()

if(WIN32)
    add_executable(wwe12 WIN32 ${WWE12_SOURCES})
elseif(ANDROID)
    add_library(wwe12 SHARED ${WWE12_SOURCES})  # chargée par l'APK (voir cmake/android.cmake)
else()
    add_executable(wwe12 ${WWE12_SOURCES})
endif()

# Launcher (« WWE12 Launcher.exe ») : réglages, sauvegardes, mods, mises à jour, bouton Jouer.
# Win32 + Direct3D 11 + Dear ImGui (les sources d'ImGui du SDK).
if(WIN32)
    set(WWE12_IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../recomp/rexglue-sdk/thirdparty/imgui")
    configure_file(res/launcher.rc.in "${CMAKE_CURRENT_BINARY_DIR}/launcher.rc" @ONLY)
    set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/launcher.rc" PROPERTIES
        OBJECT_DEPENDS "${WWE12_RES_DIR}/wwe12.ico;${WWE12_RES_DIR}/wwe12.png")
    add_executable(wwe12_launcher WIN32
        src/launcher/launcher.cpp
        "${CMAKE_CURRENT_BINARY_DIR}/launcher.rc"
        "${WWE12_IMGUI_DIR}/imgui.cpp"
        "${WWE12_IMGUI_DIR}/imgui_draw.cpp"
        "${WWE12_IMGUI_DIR}/imgui_tables.cpp"
        "${WWE12_IMGUI_DIR}/imgui_widgets.cpp"
        "${WWE12_IMGUI_DIR}/backends/imgui_impl_win32.cpp"
        "${WWE12_IMGUI_DIR}/backends/imgui_impl_dx11.cpp")
    target_include_directories(wwe12_launcher PRIVATE "${WWE12_IMGUI_DIR}" "${WWE12_IMGUI_DIR}/backends"
        "${CMAKE_CURRENT_SOURCE_DIR}/../recomp/rexglue-sdk/thirdparty/vulkan-headers/include")
    target_link_libraries(wwe12_launcher PRIVATE d3d11 dxgi d3dcompiler winhttp windowscodecs ole32 shell32)
    set_target_properties(wwe12_launcher PROPERTIES OUTPUT_NAME "WWE12 Launcher")
    add_dependencies(wwe12 wwe12_launcher)

    # Mod Maker (« WWE12 Mod Maker.exe », à côté du jeu) : fabrique les mods (.svrmod). Basé sur celui du portage
    # SvR 2011 de Kaiko (crédit dans chaque fichier repris) ; partage le style, les mods et la lecture du jeu
    # avec le launcher (src/launcher).
    # Vorbis encoder of the Mod Maker (ported themes written like the disc's Wwise Vorbis themes): aoTuV beta6.03
    # (libvorbis by Xiph + Aoyumi's tuning, BSD-3) and libogg 1.3.5 (BSD-3), encoder files only, unchanged.
    set(WWE12_VORBIS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/modmaker/third_party/vorbis_aotuv")
    set(WWE12_OGG_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/modmaker/third_party/libogg")
    set(WWE12_VORBIS_SOURCES)
    foreach(f mdct smallft block envelope window lsp lpc analysis synthesis psy info floor1 floor0 res0 mapping0
            registry codebook sharedbook lookup bitrate vorbisenc)
        list(APPEND WWE12_VORBIS_SOURCES "${WWE12_VORBIS_DIR}/lib/${f}.c")
    endforeach()
    add_library(wwe12_vorbisenc STATIC ${WWE12_VORBIS_SOURCES}
        "${WWE12_OGG_DIR}/src/bitwise.c" "${WWE12_OGG_DIR}/src/framing.c")
    target_include_directories(wwe12_vorbisenc PUBLIC "${WWE12_VORBIS_DIR}/include" "${WWE12_OGG_DIR}/include"
        PRIVATE "${WWE12_VORBIS_DIR}/lib")
    target_compile_definitions(wwe12_vorbisenc PRIVATE _CRT_SECURE_NO_WARNINGS)
    target_compile_options(wwe12_vorbisenc PRIVATE -w)

    configure_file(res/modmaker.rc.in "${CMAKE_CURRENT_BINARY_DIR}/modmaker.rc" @ONLY)
    set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/modmaker.rc" PROPERTIES
        OBJECT_DEPENDS "${WWE12_RES_DIR}/wwe12.ico;${WWE12_RES_DIR}/wwe12.png")
    add_executable(wwe12_modmaker WIN32
        src/modmaker/modmaker.cpp
        src/modmaker/rig_map.cpp
        src/modmaker/third_party/ufbx/ufbx.c
        src/modmaker/svrfmt/archive.cpp
        src/modmaker/svrfmt/jboy.cpp
        src/modmaker/svrfmt/pac.cpp
        src/modmaker/svrfmt/texture.cpp
        src/modmaker/svrfmt/xcompress.cpp
        src/modmaker/third_party/libmspack/lzxd.c
        src/modmaker/third_party/ooz/kraken.cpp
        src/modmaker/video/bink_decode.c
        src/modmaker/video/bink2_decode.c
        src/modmaker/video/bink_encode.c
        src/modmaker/video/movie_maker.c
        "${CMAKE_CURRENT_BINARY_DIR}/modmaker.rc"
        "${WWE12_IMGUI_DIR}/imgui.cpp"
        "${WWE12_IMGUI_DIR}/imgui_draw.cpp"
        "${WWE12_IMGUI_DIR}/imgui_tables.cpp"
        "${WWE12_IMGUI_DIR}/imgui_widgets.cpp"
        "${WWE12_IMGUI_DIR}/backends/imgui_impl_win32.cpp"
        "${WWE12_IMGUI_DIR}/backends/imgui_impl_dx11.cpp")
    # (ufbx.c: the FBX reader of the FBX import, MIT / public domain; rig_map.cpp: Kaiko's bone names.)
    # (lzxd.c: libmspack's LZX reader, LGPL 2.1: WWE '13 files are XMemCompress'd. The Mod Maker's own copy, with
    # LZX_NO_ODD_PAD: the Xbox 360 writes no pad byte after an odd stored block; the SDK's copy is unchanged.)
    # (kraken.cpp: Powzix's ooz, GPL-3.0-or-later: WWE 2K19's files.)
    set_source_files_properties(src/modmaker/third_party/ooz/kraken.cpp PROPERTIES COMPILE_OPTIONS "-msse4.1;-w")
    # (bink2_decode.c: Bink 2 frames, Paul B Mahol's FFmpeg-devel decoder, LGPL 2.1+, video/bink2/.)
    target_include_directories(wwe12_modmaker PRIVATE src/modmaker src/launcher "${WWE12_IMGUI_DIR}"
        src/modmaker/third_party/libmspack
        "${CMAKE_CURRENT_SOURCE_DIR}/../recomp/rexglue-sdk/thirdparty/xxHash"
        "${WWE12_IMGUI_DIR}/backends")
    target_link_libraries(wwe12_modmaker PRIVATE d3d11 dxgi d3dcompiler windowscodecs ole32 shell32
        mfplat mfreadwrite mfuuid propsys delayimp wwe12_vorbisenc)
    # svrfmt reads "ZLIB" entries (WWE '13's entrance graphics) with the launcher's inflate.
    target_compile_definitions(wwe12_modmaker PRIVATE SVRFMT_INFLATE LZX_NO_ODD_PAD)
    # Media Foundation is missing on Windows "N" editions: loaded only when a movie is made.
    target_link_options(wwe12_modmaker PRIVATE -Wl,/DELAYLOAD:mfplat.dll -Wl,/DELAYLOAD:mfreadwrite.dll)
    set_target_properties(wwe12_modmaker PROPERTIES OUTPUT_NAME "WWE12 Mod Maker")
    add_dependencies(wwe12 wwe12_modmaker)
endif()

# GPU Xenos émulé (plugin chargé à l'exécution, copié à côté de l'exe). Sans lui, le runtime
# démarre « without graphics system » et rien ne s'affiche tant qu'il n'y a pas de rendu natif.
# Rendu natif ajouté AVANT le SDK : plume embarque sa propre copie de VMA (Vulkan Memory
# Allocator 3.2.1) et rexruntime.dll exporte la sienne (3.3.0, SDK compilé avec Vulkan). plume
# doit précéder la bibliothèque d'import du SDK sur la ligne d'édition des liens, sinon les
# appels de reblue à VMA se résolvent vers la DLL puis entrent en conflit avec plume
# (lld : « vmaGetHeapBudgets was replaced »).
if(WWE12_NATIVE_RENDERER)
    include(cmake/native_renderer.cmake)
    wwe12_add_native_renderer(wwe12)
endif()

# Outils de test (sondes, captures automatiques) : compilés seulement si la variable
# d'environnement WWE12_DEV_PROBES est définie au moment de la configuration (build.ps1).
if(DEFINED ENV{WWE12_DEV_PROBES})
    target_compile_definitions(wwe12 PRIVATE WWE12_DEV_PROBES)
endif()

# Arènes ajoutées (src/native/wwe12_arena_pages.cpp) : les lecteurs de pac du Mod Maker (de Kaiko).
target_sources(wwe12 PRIVATE src/modmaker/svrfmt/archive.cpp src/modmaker/svrfmt/pac.cpp
    src/modmaker/svrfmt/texture.cpp src/modmaker/svrfmt/jboy.cpp)
target_include_directories(wwe12 PRIVATE src/modmaker)
target_compile_definitions(wwe12 PRIVATE SVRFMT_NO_XCOMPRESS)

rexglue_setup_target(wwe12 GPU_PLUGINS xenos)
if(ANDROID)
    include(cmake/android.cmake)
endif()

# Réglages d'exécution par défaut, lus au démarrage depuis le dossier de l'exe.
add_custom_command(TARGET wwe12 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_CURRENT_SOURCE_DIR}/config/wwe12.toml
        $<TARGET_FILE_DIR:wwe12>/wwe12.toml
    VERBATIM
)

# wwe12_d3d12.exe : le même jeu avec le rendu D3D12 (re:Blue compilé REBLUE_D3D12). Le launcher
# lance l'un ou l'autre selon gpu_backend. Il réutilise le code du jeu déjà compilé (wwe12_recomp)
# au lieu de le recompiler.
if(WIN32 AND WWE12_NATIVE_RENDERER AND WWE12_D3D12_EXE AND TARGET wwe12_recomp)
    add_executable(wwe12_d3d12 WIN32 ${WWE12_SOURCES})
    wwe12_add_native_renderer(wwe12_d3d12 D3D12)
    if(DEFINED ENV{WWE12_DEV_PROBES})
        target_compile_definitions(wwe12_d3d12 PRIVATE WWE12_DEV_PROBES)
    endif()
    target_sources(wwe12_d3d12 PRIVATE src/modmaker/svrfmt/archive.cpp src/modmaker/svrfmt/pac.cpp
        src/modmaker/svrfmt/texture.cpp src/modmaker/svrfmt/jboy.cpp)
    target_include_directories(wwe12_d3d12 PRIVATE src/modmaker)
    target_compile_definitions(wwe12_d3d12 PRIVATE SVRFMT_NO_XCOMPRESS)
    # Ce que rexglue_setup_target fait, sans recompiler le code du jeu.
    target_link_libraries(wwe12_d3d12 PRIVATE wwe12_recomp)
    add_dependencies(wwe12_d3d12 wwe12_codegen)
    target_include_directories(wwe12_d3d12 PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${REXGLUE_ENTRYPOINT_INCLUDE_DIR})
    target_link_libraries(wwe12_d3d12 PRIVATE rex::runtime)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/metadata/icons")
        rexglue_embed_metadata(wwe12_d3d12
            DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/metadata/icons"
            PREFIX "icons")
    endif()
    rexglue_configure_target(wwe12_d3d12 GPU_PLUGINS xenos)
    # Ses shaders sont pré-liés à la compilation (wwe12_prelink, cmake/native_renderer.cmake) : les
    # DLL de DXC ne sont pas livrées. Elles restent dans le dossier de compilation (copiées par
    # wwe12_prelink), où l'exe de dev peut encore lier une variante manquante.
endif()

# wwe12_d3d11.exe : rendu Direct3D 11 (docs/dx11.md). Avec WWE12_D3D11_EXE=ON il est compilé avec
# les deux autres (build.ps1) ; sinon seulement sur demande (« cmake --build ... --target
# wwe12_d3d11 »). Ses shaders viennent de work/shaders/d3d11/hlsl (tools/gen_shaders.ps1).
if(WIN32 AND WWE12_NATIVE_RENDERER AND TARGET wwe12_recomp AND
   (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../work/shaders/d3d11/hlsl" OR
    EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/generated/native/dxbc_shader_cache.cpp") AND
   EXISTS "${WWE12_RECOMP_DIR}/plume/plume_d3d11.cpp")
    if(WWE12_D3D11_EXE)
        add_executable(wwe12_d3d11 WIN32 ${WWE12_SOURCES})
    else()
        add_executable(wwe12_d3d11 WIN32 EXCLUDE_FROM_ALL ${WWE12_SOURCES})
    endif()
    wwe12_add_native_renderer(wwe12_d3d11 D3D11)
    target_sources(wwe12_d3d11 PRIVATE src/modmaker/svrfmt/archive.cpp src/modmaker/svrfmt/pac.cpp
        src/modmaker/svrfmt/texture.cpp src/modmaker/svrfmt/jboy.cpp)
    target_include_directories(wwe12_d3d11 PRIVATE src/modmaker)
    target_compile_definitions(wwe12_d3d11 PRIVATE SVRFMT_NO_XCOMPRESS)
    target_link_libraries(wwe12_d3d11 PRIVATE wwe12_recomp)
    add_dependencies(wwe12_d3d11 wwe12_codegen)
    target_include_directories(wwe12_d3d11 PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${REXGLUE_ENTRYPOINT_INCLUDE_DIR})
    target_link_libraries(wwe12_d3d11 PRIVATE rex::runtime)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/metadata/icons")
        rexglue_embed_metadata(wwe12_d3d11
            DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/metadata/icons"
            PREFIX "icons")
    endif()
    rexglue_configure_target(wwe12_d3d11 GPU_PLUGINS xenos)
endif()
