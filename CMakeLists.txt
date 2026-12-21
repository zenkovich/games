cmake_minimum_required(VERSION 3.6)
project(o2Template LANGUAGES CXX)

# Common definitions
set(CMAKE_CXX_STANDARD 20)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

option(O2_WASM_EDITOR "Enables building the editor for WebAssembly" OFF)

# Per-game identity from the branch's GameInfo.json; -DGAME_* overrides it.
# Games share this repo, so a constant bundle id would make them replace each
# other on a device.
set(_game_info_file "${CMAKE_CURRENT_SOURCE_DIR}/GameInfo.json")
if(EXISTS "${_game_info_file}" AND NOT CMAKE_VERSION VERSION_LESS 3.19)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_game_info_file}")
    file(READ "${_game_info_file}" _game_info_json)
    foreach(_pair "GAME_TITLE:title" "GAME_BUNDLE_ID:bundleId"
                  "GAME_VERSION:version" "GAME_BUILD_NUMBER:build")
        string(REPLACE ":" ";" _pair "${_pair}")
        list(GET _pair 0 _game_var)
        list(GET _pair 1 _game_key)
        string(JSON _game_value ERROR_VARIABLE _game_err GET "${_game_info_json}" "${_game_key}")
        if(NOT _game_err AND NOT "${_game_value}" STREQUAL "" AND NOT ${_game_var})
            set(${_game_var} "${_game_value}")
        endif()
    endforeach()
endif()

# What the game opens with; the rest of the game lives in its scenes and scripts
if(EXISTS "${_game_info_file}" AND NOT CMAKE_VERSION VERSION_LESS 3.19)
    string(JSON GAME_START_SCENE ERROR_VARIABLE _game_err GET "${_game_info_json}" "startScene")
    string(JSON GAME_WINDOW_WIDTH ERROR_VARIABLE _game_err GET "${_game_info_json}" "windowSize" 0)
    string(JSON GAME_WINDOW_HEIGHT ERROR_VARIABLE _game_err GET "${_game_info_json}" "windowSize" 1)
endif()
if(NOT GAME_START_SCENE OR GAME_START_SCENE MATCHES "NOTFOUND$")
    set(GAME_START_SCENE "Main.scn")
endif()
if(NOT GAME_WINDOW_WIDTH OR GAME_WINDOW_WIDTH MATCHES "NOTFOUND$" OR NOT GAME_WINDOW_HEIGHT OR GAME_WINDOW_HEIGHT MATCHES "NOTFOUND$")
    set(GAME_WINDOW_WIDTH 1280)
    set(GAME_WINDOW_HEIGHT 800)
endif()

if(NOT GAME_TITLE)
    set(GAME_TITLE "o2 Template")
endif()
if(NOT GAME_BUNDLE_ID)
    set(GAME_BUNDLE_ID "com.o2.template")
endif()
if(NOT GAME_VERSION)
    set(GAME_VERSION "1.0.0")
endif()
if(NOT GAME_BUILD_NUMBER)
    set(GAME_BUILD_NUMBER "1")
endif()
if(NOT GAME_BUILD_NUMBER MATCHES "^[0-9]+$")
    message(FATAL_ERROR "GameInfo.json: build is a whole number, not ${GAME_BUILD_NUMBER}")
endif()

# What the build is (o2libs/Core/BuildMacros.h has the macros): Debug - the cheats and the stage services, Production -
# what players get; the store it is made for; the environment of the services, empty - by the configuration.
# tools/store_build.py sets them for a store build, a plain build is a Debug one for no store.
set(GAME_CONFIG "Debug" CACHE STRING "Debug (cheats, the stage services) or Production (what players get)")
set_property(CACHE GAME_CONFIG PROPERTY STRINGS Debug Production)
set(GAME_STORE "None" CACHE STRING "The store the build is made for: None, AppStore, GooglePlay, YandexGames or Poki")
set_property(CACHE GAME_STORE PROPERTY STRINGS None AppStore GooglePlay YandexGames Poki)
set(GAME_ENVIRONMENT "" CACHE STRING "The services: stage or production; empty - stage for Debug, production for Production")
set_property(CACHE GAME_ENVIRONMENT PROPERTY STRINGS "" stage production)
set(GAME_COMMIT "" CACHE STRING "The commit a store build is made from")
set(GAME_BUILD_DATE "" CACHE STRING "The day a store build is made, YYYY-MM-DD")

if(NOT GAME_CONFIG MATCHES "^(Debug|Production)$")
    message(FATAL_ERROR "GAME_CONFIG is Debug or Production, not ${GAME_CONFIG}")
endif()
if(NOT GAME_ENVIRONMENT MATCHES "^(|stage|production)$")
    message(FATAL_ERROR "GAME_ENVIRONMENT is stage, production or empty, not ${GAME_ENVIRONMENT}")
endif()
# A store takes one platform's package
set(_game_store_platforms "None:any" "AppStore:iOS" "GooglePlay:Android" "YandexGames:Emscripten" "Poki:Emscripten")
set(_game_store_known OFF)
foreach(_pair ${_game_store_platforms})
    string(REPLACE ":" ";" _pair "${_pair}")
    list(GET _pair 0 _store)
    list(GET _pair 1 _platform)
    if(GAME_STORE STREQUAL _store)
        set(_game_store_known ON)
        if(NOT _platform STREQUAL "any" AND NOT CMAKE_SYSTEM_NAME STREQUAL _platform)
            message(FATAL_ERROR "GAME_STORE=${GAME_STORE} is a build for ${_platform}, this one is for ${CMAKE_SYSTEM_NAME}")
        endif()
    endif()
endforeach()
if(NOT _game_store_known)
    message(FATAL_ERROR "GAME_STORE is None, AppStore, GooglePlay, YandexGames or Poki, not ${GAME_STORE}")
endif()

# The stable part is the game library's definitions; the version, the build number, the commit and the day go into a
# generated header that only what includes o2libs/Core/BuildMacros.h reads - a new build number recompiles a few files
set(GAME_BUILD_DEFINITIONS "GAME_ENVIRONMENT=\"${GAME_ENVIRONMENT}\"")
if(GAME_CONFIG STREQUAL "Production")
    list(APPEND GAME_BUILD_DEFINITIONS GAME_CONFIG_DEBUG=0 GAME_CONFIG_PRODUCTION=1)
else()
    list(APPEND GAME_BUILD_DEFINITIONS GAME_CONFIG_DEBUG=1 GAME_CONFIG_PRODUCTION=0)
endif()
foreach(_pair "AppStore:APPSTORE" "GooglePlay:GOOGLEPLAY" "YandexGames:YANDEX" "Poki:POKI" "None:NONE")
    string(REPLACE ":" ";" _pair "${_pair}")
    list(GET _pair 0 _store)
    list(GET _pair 1 _macro)
    if(GAME_STORE STREQUAL _store)
        list(APPEND GAME_BUILD_DEFINITIONS GAME_STORE_${_macro}=1)
    else()
        list(APPEND GAME_BUILD_DEFINITIONS GAME_STORE_${_macro}=0)
    endif()
endforeach()

set(GAME_GENERATED_DIR "${CMAKE_BINARY_DIR}/GameGenerated")
file(WRITE "${GAME_GENERATED_DIR}/GameBuildVersion.h.new"
    "#pragma once\n"
    "#define GAME_VERSION \"${GAME_VERSION}\"\n"
    "#define GAME_BUILD_NUMBER ${GAME_BUILD_NUMBER}\n"
    "#define GAME_COMMIT \"${GAME_COMMIT}\"\n"
    "#define GAME_BUILD_DATE \"${GAME_BUILD_DATE}\"\n")
configure_file("${GAME_GENERATED_DIR}/GameBuildVersion.h.new" "${GAME_GENERATED_DIR}/GameBuildVersion.h" COPYONLY)

message(STATUS "Game: ${GAME_TITLE} — ${GAME_BUNDLE_ID} ${GAME_VERSION} (${GAME_BUILD_NUMBER}), ${GAME_CONFIG}, store ${GAME_STORE}")

# Empty team = unsigned build: compiles, but produces no installable .ipa.
set(IOS_DEVELOPMENT_TEAM "" CACHE STRING "Apple Developer Team ID used to sign iOS builds")
set(IOS_CODE_SIGN_STYLE "Automatic" CACHE STRING "Xcode signing style: Automatic or Manual")
set(IOS_PROVISIONING_PROFILE "" CACHE STRING "Provisioning profile name (Manual signing only)")

if(EMSCRIPTEN)
    set(O2_TESTS OFF CACHE BOOL "" FORCE)
    if(NOT O2_WASM_EDITOR)
        set(O2_EDITOR OFF CACHE BOOL "" FORCE)
    endif()
    # OFF builds the libraries as plain wasm objects: a link against them takes seconds
    # and little memory instead of re-optimizing the whole engine. That is what the
    # portal's build kit is made of (o2portal/tools/make-kit.ts) - its server compiles
    # only a project's own sources and links.
    option(O2_WASM_LTO "Link-time optimization of WebAssembly release builds" ON)
    if(CMAKE_BUILD_TYPE STREQUAL "Release" AND NOT O2_WASM_LTO)
        add_compile_options(-Os -msimd128 -DNDEBUG)
        add_link_options(-O1 -msimd128)
    elseif(CMAKE_BUILD_TYPE STREQUAL "Release")
        # Size-optimized (-Oz: like -Os with extra size passes) + LTO + WebAssembly SIMD
        add_compile_options(-Oz -flto -msimd128 -DNDEBUG)
        add_link_options(-Oz -flto -msimd128)
    elseif(CMAKE_BUILD_TYPE STREQUAL "Debug")
        # DWARF must be emitted at compile AND preserved through link
        # so Chrome's C/C++ DevTools extension can step through sources.
        add_compile_options(-O0 -g3 -fno-inline -fno-omit-frame-pointer)
        add_link_options(-O0 -g3)
    endif()
endif()

if(ANDROID)
    set(O2_TESTS OFF CACHE BOOL "" FORCE)
    set(O2_EDITOR OFF CACHE BOOL "" FORCE)

    # Size: 42.6 -> 8.9 MB. Only the JNI entries need exporting; JNIEXPORT keeps them.
    # Release only — AGP names that config RelWithDebInfo, and Debug must keep its
    # symbols and its build speed.
    option(O2_ANDROID_SIZE_OPT "Hide non-exported symbols and GC unused sections" ON)
    # -Oz stops inlining the vector math and outlines the hot loops, which costs the CPU of every frame
    set(O2_ANDROID_OPT_LEVEL "-O2" CACHE STRING "Optimization level of Android release builds")
    if(O2_ANDROID_SIZE_OPT AND NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
        add_compile_options(-fvisibility=hidden -fvisibility-inlines-hidden
                            -ffunction-sections -fdata-sections
                            ${O2_ANDROID_OPT_LEVEL} -g0)

        # The engine's try/catch is all in its WebAssembly-only sources.
        option(O2_ANDROID_NO_EXCEPTIONS "Compile without C++ exceptions" ON)
        # Off means no readable backtrace in native crash dumps.
        option(O2_ANDROID_UNWIND "Keep unwind tables" OFF)
        if(O2_ANDROID_NO_EXCEPTIONS)
            add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>)
            add_compile_definitions(PUGIXML_NO_EXCEPTIONS)
        endif()
        if(NOT O2_ANDROID_UNWIND)
            add_compile_options(-fno-unwind-tables -fno-asynchronous-unwind-tables)
        endif()

        option(O2_ANDROID_LTO "Link with ThinLTO" ON)
        if(O2_ANDROID_LTO)
            add_compile_options(-flto=thin)
            add_link_options(-flto=thin)
        endif()

        # icf=safe, not all: delegate removal compares raw function pointers.
        # Packed relocations need API 23; minSdk here is 24.
        add_link_options(-Wl,--gc-sections -Wl,--exclude-libs,ALL -Wl,--icf=safe
                         -Wl,--pack-dyn-relocs=android)
    endif()
endif()

# Release only — the mac Debug preset is the dev/editor build and needs its
# symbols, its build speed and (for gtest) its exceptions.
if(APPLE)
    option(O2_APPLE_SIZE_OPT "Size-optimize Apple release builds" ON)
    # Off: boost::stacktrace and utf8cpp reach the PCH here and both throw, while
    # Mach-O's unwind data costs ~1 MB against 5.4 MB for ELF's .eh_frame.
    option(O2_APPLE_NO_EXCEPTIONS "Apple release without C++ exceptions" OFF)
    # -Oz stops inlining the vector math and outlines the hot loops: a phone spends that in the CPU of every frame
    if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
        set(O2_APPLE_OPT_LEVEL "-O2" CACHE STRING "Optimization level of Apple release builds")
    else()
        set(O2_APPLE_OPT_LEVEL "-Oz" CACHE STRING "Optimization level of Apple release builds")
    endif()
    if(O2_APPLE_SIZE_OPT)
        add_compile_options($<$<CONFIG:Release>:${O2_APPLE_OPT_LEVEL}>
                            $<$<CONFIG:Release>:-fvisibility=hidden>
                            $<$<CONFIG:Release>:-fvisibility-inlines-hidden>
                            $<$<CONFIG:Release>:-flto=thin>)
        # -dead_strip is ld64's --gc-sections; unwind info stays, ObjC needs it.
        add_link_options($<$<CONFIG:Release>:-flto=thin>
                         $<$<CONFIG:Release>:-Wl,-dead_strip>)
        if(O2_APPLE_NO_EXCEPTIONS)
            add_compile_options($<$<AND:$<CONFIG:Release>,$<COMPILE_LANGUAGE:CXX>>:-fno-exceptions>)
            add_compile_definitions($<$<CONFIG:Release>:PUGIXML_NO_EXCEPTIONS>)
        endif()
    endif()
endif()

option(O2_TESTS "Enables o2 tests with Google Test" ON)
set(O2_MSVC_MP_COUNT "" CACHE STRING "MSVC /MP process count; empty uses compiler default, 0 disables /MP")

if(MSVC)
    if(O2_MSVC_MP_COUNT STREQUAL "0")
        set(O2_MSVC_MP_FLAG "")
    elseif(O2_MSVC_MP_COUNT STREQUAL "")
        set(O2_MSVC_MP_FLAG "/MP")
    else()
        set(O2_MSVC_MP_FLAG "/MP${O2_MSVC_MP_COUNT}")
    endif()
endif()

if(O2_TESTS)
    enable_testing()
endif()

if(MSVC AND O2_ASAN)
    add_compile_definitions(_DISABLE_STRING_ANNOTATION _DISABLE_VECTOR_ANNOTATION _DISABLE_ITERATOR_ANNOTATION)
    add_compile_options(-fsanitize=address)
endif()

if(MSVC)
    add_compile_definitions(_HAS_ITERATOR_DEBUGGING=0)
endif()

# o2 libraries
add_subdirectory(o2)

# o2libs: optional modules on top of o2. A module is in the build when its option is ON
set(O2LIBS_REMOTE_CONFIG ON CACHE BOOL "o2libs: remote configs and A/B tests client")
set(O2LIBS_SAVES ON CACHE BOOL "o2libs: player saves")
set(O2LIBS_PACKS ON CACHE BOOL "o2libs: content packs and patches over a CDN")
add_subdirectory(o2libs)

# Vendored CDT throws and has no switch for it, so its two includers keep
# exceptions (and can't share the PCH, which is built without them).
if((ANDROID AND O2_ANDROID_NO_EXCEPTIONS AND NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
   OR (APPLE AND O2_APPLE_NO_EXCEPTIONS))
    foreach(_cdt_src "Scene/Components/MeshComponent.cpp"
                     "Scene/Components/SkinningMeshComponent.cpp")
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/o2/Framework/Sources/o2/${_cdt_src}"
                     TARGET_DIRECTORY o2Framework
                     APPEND PROPERTY COMPILE_OPTIONS -fexceptions -funwind-tables)
        set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/o2/Framework/Sources/o2/${_cdt_src}"
                     TARGET_DIRECTORY o2Framework
                     PROPERTY SKIP_PRECOMPILE_HEADERS ON)
    endforeach()
endif()

set(BIN_OUTPUTDIR "${CMAKE_CURRENT_SOURCE_DIR}/Bin/${O2_PLATFORM}")

function(set_target_output_directories TARGET_NAME)
    set_target_properties(${TARGET_NAME} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${BIN_OUTPUTDIR}
        RUNTIME_OUTPUT_DIRECTORY_DEBUG ${BIN_OUTPUTDIR}
        RUNTIME_OUTPUT_DIRECTORY_MINSIZEREL ${BIN_OUTPUTDIR}
        RUNTIME_OUTPUT_DIRECTORY_RELEASE ${BIN_OUTPUTDIR}
        RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO ${BIN_OUTPUTDIR}
    )
endfunction()

# Game library
add_library(GameLib STATIC)

set(GameLib_SOURCES_DIRS "Sources/Game/*.h" "Sources/Game/*.cpp")
if (APPLE)
    enable_language(OBJCXX)
    list(APPEND GameLib_SOURCES_DIRS "Sources/Game/*.mm" "Sources/Game/*.m")
endif()

file(GLOB_RECURSE GameLib_SOURCES ${GameLib_SOURCES_DIRS})

# Objective-C++ sources import the Apple frameworks before the engine: the precompiled engine header (its
# "using namespace o2") would clash with their types
set(GameLib_OBJC_SOURCES ${GameLib_SOURCES})
list(FILTER GameLib_OBJC_SOURCES INCLUDE REGEX "\\.mm?$")
if (GameLib_OBJC_SOURCES)
    set_source_files_properties(${GameLib_OBJC_SOURCES} PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
endif()

target_sources(GameLib PRIVATE ${GameLib_SOURCES})
target_include_directories(GameLib PUBLIC "Sources/Game" "${GAME_GENERATED_DIR}")
target_compile_definitions(GameLib PRIVATE GAME_TITLE="${GAME_TITLE}" GAME_START_SCENE="${GAME_START_SCENE}"
                           GAME_WINDOW_WIDTH=${GAME_WINDOW_WIDTH} GAME_WINDOW_HEIGHT=${GAME_WINDOW_HEIGHT})
# The game's sources and everything that links them - the entry points, the tests, the editor - see the build's macros;
# the engine does not, so a new build number recompiles the game alone
target_compile_definitions(GameLib PUBLIC ${GAME_BUILD_DEFINITIONS})

if(ANDROID)
    # NDK lld is more aggressive than ld64 about pruning archive members even
    # when their only external symbols are referenced via extern-function
    # anchors in the aggregator TUs. Force-link to be safe.
    # Using raw -Wl,--whole-archive instead of $<LINK_LIBRARY:WHOLE_ARCHIVE,...>
    # because Android SDK-bundled CMake 3.22.1 does not know the generator expression
    # (introduced in 3.24).
    target_link_options(GameLib PUBLIC
        "-Wl,--whole-archive" "$<TARGET_FILE:o2Framework>" "-Wl,--no-whole-archive")
    target_link_libraries(GameLib PUBLIC o2Framework)
else()
    # On WebAssembly a plain archive link lets wasm-ld drop unreferenced members;
    # type registration survives because the aggregator calls every __RegisterClass__
    target_link_libraries(GameLib PUBLIC o2Framework)
endif()

if(MSVC)
    target_compile_options(GameLib PRIVATE ${O2_MSVC_MP_FLAG} "/bigobj")
else()
    set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} ${O2_C_FLAGS}")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${O2_CXX_FLAGS}")
    set(CMAKE_OBJCXX_FLAGS "${CMAKE_OBJCXX_FLAGS} ${O2_OBJCXX_FLAGS}")
endif()

# Codegen (native host-only — skip when cross-compiling to iOS / WebAssembly / Android)
if(NOT CMAKE_SYSTEM_NAME STREQUAL "iOS" AND NOT EMSCRIPTEN AND NOT ANDROID)
    add_custom_target(GameLibCodegen
                      COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/o2/CodeTool/Bin/o2CodeTool
                              -project GameLib
                              -sources "${CMAKE_CURRENT_SOURCE_DIR}/Sources/Game"
                              -parent_projects "${CMAKE_CURRENT_SOURCE_DIR}/o2/Framework/Sources/o2/CodeToolCache.xml ${O2LIBS_CODEGEN_CACHES}"
                      COMMENT "Run CodeTool: ${CMAKE_CURRENT_SOURCE_DIR}/o2/CodeTool/Bin/o2CodeTool "
                              "-project GameLib "
                              "-sources \"${CMAKE_CURRENT_SOURCE_DIR}/Sources/Game\" "
                              "-parent_projects \"${CMAKE_CURRENT_SOURCE_DIR}/o2/Framework/Sources/o2/CodeToolCache.xml ${O2LIBS_CODEGEN_CACHES}\""
    )
    add_dependencies(GameLibCodegen o2CodeTool o2FrameworkCodegen)
    add_dependencies(GameLib o2Framework GameLibCodegen)
else()
    add_dependencies(GameLib o2Framework)
endif()

o2libs_link(GameLib GameLibCodegen)

# Assets builder (not built for iOS / WebAssembly / Android - use pre-built host tools)
if(NOT CMAKE_SYSTEM_NAME STREQUAL "iOS" AND NOT EMSCRIPTEN AND NOT ANDROID)
    add_executable(AssetsBuilder)
    target_sources(AssetsBuilder PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/o2/AssetsBuildTool/Sources/o2AssetBuilder/AssetsBuilderRunner.cpp)

    target_link_libraries(AssetsBuilder
        PUBLIC
            o2AssetsBuilder
            GameLib
    )

    if(MSVC)
        target_compile_options(AssetsBuilder PRIVATE ${O2_MSVC_MP_FLAG} "/Zc:__cplusplus" "/bigobj")
    elseif (UNIX)
        target_compile_options(AssetsBuilder PRIVATE -Wno-pedantic)
    endif()

    set_target_output_directories(AssetsBuilder)

    # Build assets step
    add_custom_target(BuildAssets
        COMMAND ${BIN_OUTPUTDIR}/AssetsBuilder -platform ${O2_PLATFORM} -source "${CMAKE_CURRENT_SOURCE_DIR}/Assets/" -target "${CMAKE_CURRENT_SOURCE_DIR}/BuiltAssets/${O2_PLATFORM}/Data/" -target-tree "${CMAKE_CURRENT_SOURCE_DIR}/BuiltAssets/${O2_PLATFORM}/Data.json" -compressor-config "${CMAKE_CURRENT_SOURCE_DIR}/o2/CompressToolsConfig.json"
        COMMENT "Build o2 assets: -platform ${O2_PLATFORM} -source \"${CMAKE_CURRENT_SOURCE_DIR}/Assets/\" -target \"${CMAKE_CURRENT_SOURCE_DIR}/BuiltAssets/${O2_PLATFORM}/Data/\" -target-tree \"${CMAKE_CURRENT_SOURCE_DIR}/BuiltAssets/${O2_PLATFORM}/Data.json\" -compressor-config \"${CMAKE_CURRENT_SOURCE_DIR}/o2/CompressToolsConfig.json\""
    )

    add_dependencies(BuildAssets o2AssetsBuilder AssetsBuilder)
else()
    # For iOS / WebAssembly, create a dummy BuildAssets target (assets should be pre-built using host tools)
    add_custom_target(BuildAssets
        COMMENT "Skipping asset build (use host tools to pre-build assets)"
    )
endif()

# Game App
if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
    add_executable(Game MACOSX_BUNDLE)
elseif(ANDROID)
    # On Android the "app" is a JNI shared library loaded by a Java Activity.
    add_library(Game SHARED)
else()
    add_executable(Game)
endif()

# The icon of the game's executable: the icon resource on Windows, the Finder icon on Mac (the Dock and window icon is
# set at the start by GameApplication)
if (WIN32 AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Platforms/Icon/Game.rc")
    target_sources(Game PRIVATE "Platforms/Icon/Game.rc")
elseif (APPLE AND NOT CMAKE_SYSTEM_NAME STREQUAL "iOS" AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Platforms/Icon/Game.icns")
    add_custom_command(TARGET Game POST_BUILD
        COMMAND osascript -l JavaScript "${CMAKE_CURRENT_SOURCE_DIR}/o2/Editor/Platforms/AppIcon/SetFileIcon.js"
                "${CMAKE_CURRENT_SOURCE_DIR}/Platforms/Icon/Game.icns" "$<TARGET_FILE:Game>" > /dev/null || true
        COMMENT "Setting the icon of the game executable")
endif()

if (APPLE)
    # PetStoryShaders is the Metal shader library target defined inside the o2 engine
    # (o2/Framework/Sources/o2/Render/{Mac,iOS}/CMakeLists.txt)
    if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
        target_embed_metal_shader_libraries(Game PetStoryShaders)
        add_dependencies(Game PetStoryShaders)
    else()
        target_metal_shader_libraries(Game PetStoryShaders)
    endif()
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
    target_sources(Game PRIVATE "Platforms/iOS/Game/main.mm")

    set_target_properties(Game PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_GUI_IDENTIFIER "${GAME_BUNDLE_ID}"
        MACOSX_BUNDLE_BUNDLE_VERSION "${GAME_BUILD_NUMBER}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${GAME_VERSION}"
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Platforms/iOS/Game/Info.plist"
        XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "1,2"
        XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "${GAME_BUNDLE_ID}"
        # Executable stays "Game"; these are what the home screen shows.
        XCODE_ATTRIBUTE_GAME_DISPLAY_NAME "${GAME_TITLE}"
        XCODE_ATTRIBUTE_MARKETING_VERSION "${GAME_VERSION}"
        XCODE_ATTRIBUTE_CURRENT_PROJECT_VERSION "${GAME_BUILD_NUMBER}"
        # Without these `xcodebuild archive` yields an empty Products/Applications.
        XCODE_ATTRIBUTE_SKIP_INSTALL "NO"
        XCODE_ATTRIBUTE_INSTALL_PATH "$(LOCAL_APPS_DIR)"
    )

    if(IOS_DEVELOPMENT_TEAM)
        set_target_properties(Game PROPERTIES
            XCODE_ATTRIBUTE_DEVELOPMENT_TEAM "${IOS_DEVELOPMENT_TEAM}"
            XCODE_ATTRIBUTE_CODE_SIGN_STYLE "${IOS_CODE_SIGN_STYLE}"
        )
        if(IOS_PROVISIONING_PROFILE)
            set_target_properties(Game PROPERTIES
                XCODE_ATTRIBUTE_PROVISIONING_PROFILE_SPECIFIER "${IOS_PROVISIONING_PROFILE}")
        endif()
    endif()

    # The home screen icon from the asset catalog
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Platforms/iOS/Game/Assets.xcassets")
        target_sources(Game PRIVATE "Platforms/iOS/Game/Assets.xcassets")
        set_source_files_properties("Platforms/iOS/Game/Assets.xcassets" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
        set_target_properties(Game PROPERTIES XCODE_ATTRIBUTE_ASSETCATALOG_COMPILER_APPICON_NAME "AppIcon")
    endif()

    # Add launch storyboard to the bundle
    target_sources(Game PRIVATE "Platforms/iOS/Game/Launch Screen.storyboard")
    set_source_files_properties("Platforms/iOS/Game/Launch Screen.storyboard"
        PROPERTIES MACOSX_PACKAGE_LOCATION Resources
    )

    # Copy built assets into the app bundle; the engine reads the project settings (3D gravity and scale) next to them
    add_custom_command(TARGET Game POST_BUILD
        # Files of removed assets would stay in the bundle otherwise
        COMMAND ${CMAKE_COMMAND} -E rm -rf
            "$<TARGET_BUNDLE_CONTENT_DIR:Game>/Data"
            "$<TARGET_BUNDLE_CONTENT_DIR:Game>/FrameworkData"
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/BuiltAssets/iOS"
            "$<TARGET_BUNDLE_CONTENT_DIR:Game>"
        COMMAND ${CMAKE_COMMAND} -E copy
            "${CMAKE_CURRENT_SOURCE_DIR}/ProjectSettings.json"
            "$<TARGET_BUNDLE_CONTENT_DIR:Game>/ProjectSettings.json"
    )
elseif (EMSCRIPTEN)
    target_sources(Game PRIVATE "Platforms/WebAssembly/main.cpp")
    set_target_properties(Game PROPERTIES SUFFIX ".html")
    target_link_options(Game PRIVATE
        "-sUSE_WEBGL2=1"
        "-sMIN_WEBGL_VERSION=2"
        "-sMAX_WEBGL_VERSION=2"
        "-sFULL_ES3=1"
        "-sALLOW_MEMORY_GROWTH=1"
        "-sINITIAL_MEMORY=128MB"
        "-sSTACK_SIZE=5MB"
        "-sEXPORTED_RUNTIME_METHODS=[ccall,cwrap,UTF8ToString]"
        "--shell-file=${CMAKE_CURRENT_SOURCE_DIR}/Platforms/WebAssembly/index.html"
        "--preload-file" "${CMAKE_CURRENT_SOURCE_DIR}/BuiltAssets/WebAssembly@/"
        "--preload-file=${CMAKE_CURRENT_SOURCE_DIR}/ProjectSettings.json@/ProjectSettings.json")

    # Preloaded assets are packed at link time: relink when the built assets tree changes.
    # Only track it when present — WebAssembly assets are pre-built by host tools, so on a
    # clean build (e.g. CI) the manifest is absent and must not become a phantom prerequisite.
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/BuiltAssets/WebAssembly/Data.json")
        set_property(TARGET Game APPEND PROPERTY LINK_DEPENDS
            "${CMAKE_CURRENT_SOURCE_DIR}/BuiltAssets/WebAssembly/Data.json")
    endif()
    set_property(TARGET Game APPEND PROPERTY LINK_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/ProjectSettings.json")
    if(CMAKE_BUILD_TYPE STREQUAL "Debug")
        # Runtime safety + GL diagnostics + catchable C++ exceptions.
        target_link_options(Game PRIVATE
            "-gsource-map"
            "--emit-symbol-map"
            "-sASSERTIONS=2"
            "-sSAFE_HEAP=1"
            "-sSTACK_OVERFLOW_CHECK=2"
            "-sGL_ASSERTIONS=1"
            "-sGL_DEBUG=1"
            "-sDISABLE_EXCEPTION_CATCHING=0")
    else()
        # Strip node/worker glue, shrink/close JS, no runtime checks. The symbol map
        # (function index -> name, separate .js.symbols file) feeds size analysis
        # tools without adding a byte to the .wasm itself.
        target_link_options(Game PRIVATE
            "-sASSERTIONS=0"
            "-sENVIRONMENT=web"
            "-sTEXTDECODER=2"
            "-sABORTING_MALLOC=0"
            "-sFILESYSTEM=1"
            "--emit-symbol-map")
    endif()
elseif (ANDROID)
    target_sources(Game PRIVATE "Platforms/Android/app/src/main/cpp/JavaBridge.cpp")
elseif (WIN32 OR UNIX)
    target_sources(Game PRIVATE "Platforms/Windows/AppMain.cpp")
endif()

target_link_libraries(Game PUBLIC GameLib)
add_dependencies(Game GameLib BuildAssets)

set_target_output_directories(Game)

if(MSVC)
  set_property(TARGET Game PROPERTY VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:Game>")
endif()

# Editor App
if(O2_EDITOR)
    # Editor library
    add_library(EditorLib STATIC)

    file(GLOB_RECURSE EditorLib_SOURCES "Sources/Editor/*.cpp" "Sources/Editor/*.h")
    source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} FILES ${EditorLib_SOURCES})

    target_sources(EditorLib PRIVATE ${EditorLib_SOURCES})
    target_include_directories(EditorLib PUBLIC "Sources/Editor")

    target_link_libraries(EditorLib
        PUBLIC
            o2Editor
            GameLib
    )

    # Codegen (native host-only - cross-compile builds reuse committed generated sources)
    if(NOT CMAKE_SYSTEM_NAME STREQUAL "iOS" AND NOT EMSCRIPTEN AND NOT ANDROID)
        add_custom_target(EditorLibCodegen
                          COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/o2/CodeTool/Bin/o2CodeTool -project EditorLib -sources "${CMAKE_CURRENT_SOURCE_DIR}/Sources/Editor" -parent_projects "${CMAKE_CURRENT_SOURCE_DIR}/o2/Framework/Sources/o2/CodeToolCache.xml ${CMAKE_CURRENT_SOURCE_DIR}/o2/Editor/Sources/o2Editor/CodeToolCache.xml ${CMAKE_CURRENT_SOURCE_DIR}/Sources/Game/CodeToolCache.xml"
                          COMMENT "Run CodeTool: ${CMAKE_CURRENT_SOURCE_DIR}/o2/CodeTool/Bin/o2CodeTool -project EditorLib -sources \"${CMAKE_CURRENT_SOURCE_DIR}/Sources/Editor\" -parent_projects \"o2Framework o2Editor GameLib caches\""
        )
        add_dependencies(EditorLibCodegen o2CodeTool o2FrameworkCodegen o2EditorCodegen GameLibCodegen)

        add_dependencies(EditorLib EditorLibCodegen)
    endif()

    add_dependencies(EditorLib GameLib o2Editor)

    if(MSVC)
        target_compile_options(EditorLib PRIVATE ${O2_MSVC_MP_FLAG} "/bigobj")
    endif()

    # build editor assets
    if(EMSCRIPTEN)
        # Editor assets are pre-built by host tools (AssetsBuilder -platform WebAssembly)
        add_custom_target(BuildEditorAssets
            COMMENT "Skipping editor asset build (use host tools to pre-build editor assets)"
        )
    else()
        add_custom_target(BuildEditorAssets
            COMMAND ${BIN_OUTPUTDIR}/AssetsBuilder -platform ${O2_PLATFORM} -source "${CMAKE_CURRENT_SOURCE_DIR}/o2/Editor/Assets/" -target "${CMAKE_CURRENT_SOURCE_DIR}/BuiltAssets/${O2_PLATFORM}/EditorData/" -target-tree "${CMAKE_CURRENT_SOURCE_DIR}/BuiltAssets/${O2_PLATFORM}/EditorData.json" -compressor-config "${CMAKE_CURRENT_SOURCE_DIR}/o2/CompressToolsConfig.json"
            COMMENT "Build o2 editor assets: -platform ${O2_PLATFORM} -source \"${CMAKE_CURRENT_SOURCE_DIR}/o2/Editor/Assets/\" -target \"${CMAKE_CURRENT_SOURCE_DIR}/BuiltAssets/${O2_PLATFORM}/EditorData/\" -target-tree \"${CMAKE_CURRENT_SOURCE_DIR}/BuiltAssets/${O2_PLATFORM}/EditorData.json\" -compressor-config \"${CMAKE_CURRENT_SOURCE_DIR}/o2/CompressToolsConfig.json\""
        )

        add_dependencies(BuildEditorAssets o2AssetsBuilder AssetsBuilder)
    endif()

    # Editor executable
    add_executable(Editor)

    if (APPLE)
        target_metal_shader_libraries(Editor PetStoryShaders)
    endif()

    if (EMSCRIPTEN)
        target_sources(Editor PRIVATE
            "Platforms/WebAssembly/editorMain.cpp"
            "Platforms/WebAssembly/editorAssetsBuild.cpp"
            "Platforms/WebAssembly/webSceneBridge.cpp")
        # In-browser asset rebuilds: the builder library runs inside the editor
        target_link_libraries(Editor PUBLIC o2AssetsBuilder)
        set_target_properties(Editor PROPERTIES SUFFIX ".html")
        target_link_options(Editor PRIVATE
            "-sUSE_WEBGL2=1"
            "-sMIN_WEBGL_VERSION=2"
            "-sMAX_WEBGL_VERSION=2"
            "-sFULL_ES3=1"
            "-sALLOW_MEMORY_GROWTH=1"
            "-sINITIAL_MEMORY=256MB"
            "-sMAXIMUM_MEMORY=4GB"
            "-sSTACK_SIZE=5MB"
            # The project tree is streamed from the server into MEMFS at startup
            # (no --preload-file), so the JS FS API must survive DCE.
            "-sFORCE_FILESYSTEM=1"
            "-sEXPORTED_RUNTIME_METHODS=[ccall,cwrap,UTF8ToString,FS]"
            "--shell-file=${CMAKE_CURRENT_SOURCE_DIR}/Platforms/WebAssembly/editor.html")
        set_property(TARGET Editor APPEND PROPERTY LINK_DEPENDS
            "${CMAKE_CURRENT_SOURCE_DIR}/Platforms/WebAssembly/editor.html")

        # The shell references shell/*.css|js next to the page; they are copied
        # rather than inlined, so editing them needs no relink - just a rebuild
        # of this target (or a manual copy while iterating).
        add_custom_command(TARGET Editor POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory
                    "${CMAKE_CURRENT_SOURCE_DIR}/Platforms/WebAssembly/shell"
                    "${BIN_OUTPUTDIR}/shell"
            COMMENT "Copying editor shell assets")
        if(CMAKE_BUILD_TYPE STREQUAL "Debug")
            target_link_options(Editor PRIVATE
                "-gsource-map"
                "--emit-symbol-map"
                "-sASSERTIONS=2"
                "-sSAFE_HEAP=1"
                "-sSTACK_OVERFLOW_CHECK=2"
                "-sGL_ASSERTIONS=1"
                "-sGL_DEBUG=1"
                "-sDISABLE_EXCEPTION_CATCHING=0")
        else()
            target_link_options(Editor PRIVATE
                "-sASSERTIONS=0"
                "-sENVIRONMENT=web"
                "-sTEXTDECODER=2"
                "-sABORTING_MALLOC=0"
                "-sFILESYSTEM=1"
                "--emit-symbol-map")
        endif()
    elseif (WIN32 OR UNIX)
        target_sources(Editor PRIVATE "Platforms/Windows/EditorMain.cpp")
    endif()

    target_link_libraries(Editor PUBLIC EditorLib)
    add_dependencies(Editor EditorLib BuildAssets BuildEditorAssets)

    include(o2/Editor/Platforms/AppIcon/AppIcon.cmake)
    o2_editor_app_icon(Editor)

    set_target_output_directories(Editor)

    if(MSVC)
      set_property(TARGET Editor PROPERTY VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:Editor>")
    endif()

    # ---------------------------------------------------------------- game preview
    # The web editor's second face: the game client itself, built against the
    # session's working copy instead of a packed .data, so it rebuilds assets and
    # restarts with the changes. Only worth building where that page exists.
    if (EMSCRIPTEN AND O2_WASM_EDITOR)
        add_executable(GamePreview)
        target_sources(GamePreview PRIVATE
            "Platforms/WebAssembly/previewMain.cpp"
            "Platforms/WebAssembly/previewBridge.cpp"
            "Platforms/WebAssembly/webSceneBridge.cpp")
        target_link_libraries(GamePreview PUBLIC GameLib o2AssetsBuilder)
        add_dependencies(GamePreview GameLib)
        set_target_properties(GamePreview PROPERTIES SUFFIX ".html")
        target_link_options(GamePreview PRIVATE
            "-sUSE_WEBGL2=1"
            "-sMIN_WEBGL_VERSION=2"
            "-sMAX_WEBGL_VERSION=2"
            "-sFULL_ES3=1"
            "-sALLOW_MEMORY_GROWTH=1"
            "-sINITIAL_MEMORY=256MB"
            "-sMAXIMUM_MEMORY=4GB"
            "-sSTACK_SIZE=5MB"
            # The project tree is streamed from the server into MEMFS at startup
            # (no --preload-file), so the JS FS API must survive DCE.
            "-sFORCE_FILESYSTEM=1"
            "-sEXPORTED_RUNTIME_METHODS=[ccall,cwrap,UTF8ToString,FS]"
            "-sASSERTIONS=0"
            "-sENVIRONMENT=web"
            "-sTEXTDECODER=2"
            "-sABORTING_MALLOC=0"
            "--emit-symbol-map"
            "--shell-file=${CMAKE_CURRENT_SOURCE_DIR}/Platforms/WebAssembly/preview.html")
        set_property(TARGET GamePreview APPEND PROPERTY LINK_DEPENDS
            "${CMAKE_CURRENT_SOURCE_DIR}/Platforms/WebAssembly/preview.html")
        set_target_output_directories(GamePreview)
        # Its page loads shell/preview-boot.js and shell/preview.css from next to
        # itself, the same folder the editor shell is copied into
        add_custom_command(TARGET GamePreview POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory
                    "${CMAKE_CURRENT_SOURCE_DIR}/Platforms/WebAssembly/shell"
                    "${BIN_OUTPUTDIR}/shell"
            COMMENT "Copying editor shell assets")
        set_target_properties(GamePreview PROPERTIES FOLDER Apps)
    endif()

    set_target_properties(EditorLib PROPERTIES FOLDER Game)
    if(TARGET EditorLibCodegen)
        set_target_properties(EditorLibCodegen PROPERTIES FOLDER Game/Codegen)
    endif()
    set_target_properties(Editor PROPERTIES FOLDER Apps)
endif()

# Tests
if(O2_TESTS AND NOT EMSCRIPTEN AND NOT ANDROID)
    foreach(_test_target o2UtilTests o2SystemTests o2RenderTests)
        set_target_output_directories(${_test_target})
        set_target_properties(${_test_target} PROPERTIES FOLDER o2/Tests)
        add_dependencies(${_test_target} BuildAssets)
    endforeach()

    if(TARGET o2SvgRasterizer)
        set_target_output_directories(o2SvgRasterizer)
    endif()

    # Game component tests (links GameLib + shared o2 test support)
    include(GoogleTest)

    file(GLOB_RECURSE GameTests_SOURCES "Sources/GameTests/*.cpp")
    add_executable(GameTests ${GameTests_SOURCES})

    target_link_libraries(GameTests PRIVATE
        GTest::gtest
        o2TestsSupport
        GameLib
    )
    add_dependencies(GameTests GameLib o2TestsSupport BuildAssets)
    target_compile_definitions(GameTests PRIVATE GAME_JS_TESTS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/Sources/GameTests/Scripts/")

    if(MSVC)
        target_compile_options(GameTests PRIVATE ${O2_MSVC_MP_FLAG} "/Zc:__cplusplus" "/bigobj")
    endif()

    target_compile_definitions(GameTests PRIVATE GAME_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")

    set_target_output_directories(GameTests)
    set_target_properties(GameTests PROPERTIES FOLDER Game)

    o2_gtest_discover_tests(GameTests
        WORKING_DIRECTORY $<TARGET_FILE_DIR:GameTests>
    )

    # Game UI tests (rendered: real window, cursor injection and screenshots via AppTestDriver)
    file(GLOB_RECURSE GameUITests_SOURCES "Sources/GameUITests/*.cpp")
    add_executable(GameUITests ${GameUITests_SOURCES})

    target_link_libraries(GameUITests PRIVATE
        GTest::gtest
        o2TestsSupport
        GameLib
    )
    add_dependencies(GameUITests GameLib o2TestsSupport BuildAssets)

    if(MSVC)
        target_compile_options(GameUITests PRIVATE ${O2_MSVC_MP_FLAG} "/Zc:__cplusplus" "/bigobj")
    endif()

    set_target_output_directories(GameUITests)
    set_target_properties(GameUITests PROPERTIES FOLDER Game)

    o2_gtest_discover_tests(GameUITests
        WORKING_DIRECTORY $<TARGET_FILE_DIR:GameUITests>
    )

    # The game's objects in the windows of the editor (rendered: the editor's UI over a real window)
    file(GLOB_RECURSE GameEditorUITests_SOURCES "Sources/GameEditorUITests/*.cpp")
    if(O2_EDITOR AND GameEditorUITests_SOURCES)
        add_executable(GameEditorUITests ${GameEditorUITests_SOURCES})

        target_include_directories(GameEditorUITests PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/o2/Tests/EditorTests/Sources/uitests"
        )

        target_link_libraries(GameEditorUITests PRIVATE
            GTest::gtest
            EditorLib
        )
        add_dependencies(GameEditorUITests EditorLib BuildAssets BuildEditorAssets)

        if(MSVC)
            target_compile_options(GameEditorUITests PRIVATE ${O2_MSVC_MP_FLAG} "/Zc:__cplusplus" "/bigobj")
        endif()

        set_target_output_directories(GameEditorUITests)
        set_target_properties(GameEditorUITests PROPERTIES FOLDER Game)

        o2_gtest_discover_tests(GameEditorUITests
            WORKING_DIRECTORY $<TARGET_FILE_DIR:GameEditorUITests>
        )
    endif()

    o2libs_add_tests()
    if(TARGET o2libsTests)
        o2_gtest_discover_tests(o2libsTests
            WORKING_DIRECTORY $<TARGET_FILE_DIR:o2libsTests>
        )
    endif()
endif()

# Groups in IDE
set_target_properties(GameLib PROPERTIES FOLDER Game)
if(NOT CMAKE_SYSTEM_NAME STREQUAL "iOS" AND NOT EMSCRIPTEN AND NOT ANDROID)
    set_target_properties(GameLibCodegen PROPERTIES FOLDER Game/Codegen)
endif()
if(NOT CMAKE_SYSTEM_NAME STREQUAL "iOS" AND NOT EMSCRIPTEN AND NOT ANDROID)
    set_target_properties(AssetsBuilder PROPERTIES FOLDER Game/Assets)
    if(O2_EDITOR)
        set_target_properties(BuildEditorAssets PROPERTIES FOLDER Game/Assets)
    endif()
endif()
set_target_properties(BuildAssets PROPERTIES FOLDER Game/Assets)

set_target_properties(Game PROPERTIES FOLDER Apps)

# Copy LLDB formatters to binary directory for convenience (not for iOS / WebAssembly / Android)
if(NOT CMAKE_SYSTEM_NAME STREQUAL "iOS" AND NOT EMSCRIPTEN AND NOT ANDROID)
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/o2/Framework/Platforms/.lldbinit"
        "${BIN_OUTPUTDIR}/.lldbinit"
        COPYONLY
    )
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/o2/Framework/Platforms/o2_lldb_formatters.py"
        "${BIN_OUTPUTDIR}/o2_lldb_formatters.py"
        COPYONLY
    )
endif()

# Default startup target
set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT Editor)
