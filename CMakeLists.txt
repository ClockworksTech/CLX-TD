cmake_minimum_required(VERSION 3.20)
project(CLX-TD VERSION 1.0.0 LANGUAGES CXX)

# CLX TouchDesigner plugins: three custom operators built from a shared core.
#   - CLXDat  (DAT `Clx`)          — UDP receiver + decoded table
#   - CLXChop (CHOP `Clxchannels`) — control/deck values as CHOP channels
#   - CLXTop  (TOP `Clxwaveform`)  — one deck's waveform as a texture
# Windows builds .dll files; macOS builds universal .plugin bundles. No package
# manager is required — msgpack11 is vendored under third_party/.

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# Universal macOS binaries unless the caller overrides CMAKE_OSX_ARCHITECTURES.
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
  set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
endif()

set(SDK_INCLUDE "${CMAKE_CURRENT_SOURCE_DIR}/include")
set(MSGPACK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/msgpack11")

# Shared translation units compiled into BOTH plugins so the ClxReceiver object
# layout is identical when the CHOP reads the DAT instance across the boundary.
set(SHARED_SOURCES
  "${CMAKE_CURRENT_SOURCE_DIR}/src/clx_receiver.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/clx_waveform.cpp"
  "${MSGPACK_DIR}/msgpack11.cpp"
)

# Turn a MODULE library into a TouchDesigner-loadable artifact: a .plugin
# bundle on macOS, a plain .dll on Windows.
function(add_td_plugin target)
  set(PLUGIN_NAME "${target}")
  add_library(${target} MODULE ${ARGN} ${SHARED_SOURCES})
  target_include_directories(${target} PRIVATE "${SDK_INCLUDE}" "${MSGPACK_DIR}")
  set_target_properties(${target} PROPERTIES PREFIX "")

  if(APPLE)
    set(plist "${CMAKE_CURRENT_BINARY_DIR}/${target}_Info.plist")
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/cmake/Info.plist.in" "${plist}" @ONLY)
    set_target_properties(${target} PROPERTIES
      BUNDLE TRUE
      BUNDLE_EXTENSION "plugin"
      MACOSX_BUNDLE_INFO_PLIST "${plist}"
    )
  elseif(WIN32)
    set_target_properties(${target} PROPERTIES SUFFIX ".dll")
  endif()
endfunction()

add_td_plugin(CLXDat  "${CMAKE_CURRENT_SOURCE_DIR}/src/clx_dat.cpp")
add_td_plugin(CLXChop "${CMAKE_CURRENT_SOURCE_DIR}/src/clx_chop.cpp")
add_td_plugin(CLXTop  "${CMAKE_CURRENT_SOURCE_DIR}/src/clx_top.cpp")

# Tests for the waveform protocol code, which doesn't need TouchDesigner:
#   ctest --test-dir build -C Release
# or run clx_tests with a Clockworks .rwf cache file to try a real waveform.
enable_testing()
add_executable(clx_tests
  "${CMAKE_CURRENT_SOURCE_DIR}/tests/clx_tests.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/clx_waveform.cpp"
  "${MSGPACK_DIR}/msgpack11.cpp"
)
target_include_directories(clx_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src" "${MSGPACK_DIR}")
add_test(NAME clx_tests COMMAND clx_tests)
