# Hot CofVIe: a VISE plugin for GTA VI (Windows x64, MSVC).
#   cmake -S . -B build -G "Visual Studio 17 2022" -A x64
#   cmake --build build --config Release
# Output: build/plugins/hotcofvie.asi (the host: stays loaded) and build/plugins/hotcofvie_core.dll (the menu, hot
# coffee, clothing and animation tools; reloaded while the game runs). See README.md for installing.
cmake_minimum_required(VERSION 3.24)
project(hot_cofvie VERSION 1.3.4 LANGUAGES C CXX)

if(NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "Hot CofVIe builds with MSVC for x64 (Visual Studio 2022 or newer)")
endif()

option(HOTCOFVIE_DEV "Research commands too (peek/poke game memory, any native by name): never for players" OFF)

# The host-core API and the menu library (plugin/sdk, from the ScriptHook VI SDK: see plugin/sdk/README.md).
set(HCV_SDK_INCLUDE "${CMAKE_CURRENT_SOURCE_DIR}/plugin/sdk")

function(hcv_defaults tgt)
  set_target_properties(${tgt} PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON C_STANDARD 11
                        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  target_include_directories(${tgt} PRIVATE ${HCV_SDK_INCLUDE} ${CMAKE_CURRENT_SOURCE_DIR}/third_party/vise)
  target_compile_definitions(${tgt} PRIVATE HCV_PLATFORM_WIN64=1 WIN32_LEAN_AND_MEAN NOMINMAX _CRT_SECURE_NO_WARNINGS
                             HOTCOFVIE_VERSION="${PROJECT_VERSION}")
  target_compile_options(${tgt} PRIVATE /utf-8 /bigobj $<$<COMPILE_LANGUAGE:CXX>:/permissive->)
  if(HOTCOFVIE_DEV)
    target_compile_definitions(${tgt} PRIVATE HOTCOFVIE_DEV=1)
  endif()
endfunction()

function(hcv_output tgt)
  foreach(cfg "" _DEBUG _RELEASE _RELWITHDEBINFO _MINSIZEREL)
    set_target_properties(${tgt} PROPERTIES LIBRARY_OUTPUT_DIRECTORY${cfg} ${CMAKE_BINARY_DIR}/plugins
                          RUNTIME_OUTPUT_DIRECTORY${cfg} ${CMAKE_BINARY_DIR}/plugins)
  endforeach()
endfunction()

# hotcofvie.asi, the host: the outfit hook, keys, the state kept across reloads; it runs hotcofvie_core.dll and
# reloads it when the file changes (or on Ctrl+F5). See plugin/host_api.h.
add_library(hotcofvie SHARED plugin/hotcofvie_host.cpp)
set_target_properties(hotcofvie PROPERTIES PREFIX "" SUFFIX ".asi")
hcv_defaults(hotcofvie)
hcv_output(hotcofvie)

# hotcofvie_core.dll is one translation unit; its parts (plugin/core_*.inl) are listed for the IDE only.
file(GLOB CORE_PARTS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/plugin/core_*.inl ${CMAKE_CURRENT_SOURCE_DIR}/plugin/commands/*.inl ${CMAKE_CURRENT_SOURCE_DIR}/plugin/rows/*.inl)
set_source_files_properties(${CORE_PARTS} PROPERTIES HEADER_FILE_ONLY TRUE)
add_library(hotcofvie_core SHARED plugin/hotcofvie_core.cpp ${CORE_PARTS})
hcv_defaults(hotcofvie_core)
hcv_output(hotcofvie_core)

# Selftests (no game needed): the ini parsers; the host's hook on a fake image and the core loaded, ticked and
# reloaded with its state kept.
enable_testing()
# the core selftest's modules (plugin/selftests/: one file per module, listed in all.inl)
file(GLOB SELFTEST_PARTS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/plugin/selftests/*.inl ${CMAKE_CURRENT_SOURCE_DIR}/plugin/selftests/*.h)
set_source_files_properties(${SELFTEST_PARTS} PROPERTIES HEADER_FILE_ONLY TRUE)
add_executable(hotcofvie_core_selftest plugin/hotcofvie_core.cpp ${CORE_PARTS} ${SELFTEST_PARTS})
hcv_defaults(hotcofvie_core_selftest)
target_compile_definitions(hotcofvie_core_selftest PRIVATE WARDROBE_SELFTEST)
add_test(NAME core_selftest COMMAND hotcofvie_core_selftest)
add_executable(hotcofvie_selftest plugin/hotcofvie_host.cpp)
hcv_defaults(hotcofvie_selftest)
target_compile_definitions(hotcofvie_selftest PRIVATE HOST_SELFTEST "CORE_DLL=\"$<TARGET_FILE:hotcofvie_core>\"")
add_dependencies(hotcofvie_selftest hotcofvie_core)
add_test(NAME host_selftest COMMAND hotcofvie_selftest)
