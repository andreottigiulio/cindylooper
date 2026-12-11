cmake_minimum_required(VERSION 3.20)

project(CindyLooper VERSION 0.3.8 LANGUAGES CXX)
enable_language(RC)   # app.rc embeds assets/project.ico

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Executables always land in <repo>/bin regardless of generator or config.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/bin")
foreach(cfg IN ITEMS DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
  set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${cfg} "${CMAKE_SOURCE_DIR}/bin")
endforeach()

# Vendored SDK by default; override with -DASIOSDK_DIR=<path>.
set(ASIOSDK_DIR "${CMAKE_SOURCE_DIR}/ASIOSDK" CACHE PATH
    "ASIO SDK root (must contain common/ and host/)")
if(NOT EXISTS "${ASIOSDK_DIR}/common/asio.cpp"
   OR NOT EXISTS "${ASIOSDK_DIR}/host/asiodrivers.cpp"
   OR NOT EXISTS "${ASIOSDK_DIR}/host/pc/asiolist.cpp")
  message(FATAL_ERROR "ASIO SDK non trovato in '${ASIOSDK_DIR}' (attesi common/ e host/).")
endif()

option(CINDYLOOPER_BUILD_ASIO_TEST
       "Build the standalone ASIO load/unload smoke test (src/test-asio.cpp)" OFF)

set(ASIO_SOURCES
  "${ASIOSDK_DIR}/common/asio.cpp"
  "${ASIOSDK_DIR}/host/asiodrivers.cpp"
  "${ASIOSDK_DIR}/host/pc/asiolist.cpp")

add_library(asio_host STATIC ${ASIO_SOURCES})
target_include_directories(asio_host PUBLIC
  "${ASIOSDK_DIR}/common"
  "${ASIOSDK_DIR}/host"
  "${ASIOSDK_DIR}/host/pc")
# IEEE754_64FLOAT must match between the SDK and the app (samples as double).
# No WIN32_LEAN_AND_MEAN here on purpose: the SDK headers need the COM types
# (interface, IUnknown, LPOLESTR) that windows.h only exposes via ole2/objbase.
target_compile_definitions(asio_host PUBLIC
  IEEE754_64FLOAT=1
  _CRT_SECURE_NO_WARNINGS)

set(APP_LIBS asio_host ole32 user32 gdi32 advapi32 comctl32
             shell32 mfplat mfreadwrite mfuuid wininet winmm dwmapi)

add_executable(cindylooper WIN32 src/main.cpp app.rc)
target_link_libraries(cindylooper PRIVATE ${APP_LIBS})
# app.rc references assets/project.ico relative to the repository root.
target_include_directories(cindylooper PRIVATE "${CMAKE_SOURCE_DIR}")

if(CINDYLOOPER_BUILD_ASIO_TEST)
  add_executable(asio-test WIN32 src/test-asio.cpp)
  target_link_libraries(asio-test PRIVATE ${APP_LIBS})
endif()

if(MSVC)
  # Static CRT so bin\*.exe runs on a clean Windows without the VC++ redist.
  set_property(TARGET cindylooper asio_host
               PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  if(CINDYLOOPER_BUILD_ASIO_TEST)
    set_property(TARGET asio-test
                 PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  endif()

  foreach(t IN ITEMS cindylooper asio-test)
    if(TARGET ${t})
      target_compile_options(${t} PRIVATE /W3 /O2 /EHsc /wd4267)
    endif()
  endforeach()
  target_compile_options(asio_host PRIVATE /W3 /O2 /EHsc)
else()
  # Vendor code is not warning-clean; keep our own sources strict instead.
  target_compile_options(asio_host PRIVATE -w)
  foreach(t IN ITEMS cindylooper asio-test)
    if(TARGET ${t})
      target_compile_options(${t} PRIVATE
        -Wall -Wextra -Wno-unused-parameter -O2)
      target_link_options(${t} PRIVATE -static -static-libgcc -static-libstdc++)
    endif()
  endforeach()
endif()
