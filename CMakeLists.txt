cmake_minimum_required(VERSION 3.20)
project(PrivateCursorStudio VERSION 1.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# One C/C++ runtime for EVERY target. Static (/MT) means the app needs no Visual C++ Redistributable.
# (Mixing /MT and /MD between pcs_core and the exe causes LNK4217 / LNK1169.)
if(MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# ---------------------------------------------------------------- portable core (all platforms)
add_library(pcs_core STATIC
  src/core/json.cpp src/core/settings.cpp src/core/store.cpp src/core/hotkey.cpp src/core/privacy.cpp)
target_include_directories(pcs_core PUBLIC src/core)
if(MSVC)
  target_compile_options(pcs_core PRIVATE /W4 /permissive- /utf-8)
else()
  target_compile_options(pcs_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

enable_testing()
add_executable(pcs_tests
  tests/test_main.cpp tests/test_json_settings.cpp tests/test_privacy_hotkey.cpp tests/test_anim.cpp)
target_link_libraries(pcs_tests PRIVATE pcs_core)
if(MSVC)
  target_compile_options(pcs_tests PRIVATE /W4 /utf-8)
endif()
add_test(NAME core_unit_tests COMMAND pcs_tests)

# ---------------------------------------------------------------- Windows application
if(WIN32)
  enable_language(RC)
  add_executable(PrivateCursorStudio WIN32
    src/win/main.cpp src/win/app.cpp src/win/platform.cpp src/win/input.cpp src/win/overlay.cpp
    src/win/sprite.cpp src/win/engine.cpp src/win/effects.cpp src/win/ui.cpp src/win/dashboard.cpp src/win/selftest.cpp resources/app.rc)
  target_link_libraries(PrivateCursorStudio PRIVATE pcs_core
    gdiplus user32 gdi32 shell32 advapi32 comdlg32 winmm)
  # NOTE: deliberately NO ws2_32 / wininet / winhttp / urlmon: the app has no networking capability.
  target_compile_definitions(PrivateCursorStudio PRIVATE UNICODE _UNICODE _CRT_SECURE_NO_WARNINGS)
  if(MSVC)
    target_compile_options(PrivateCursorStudio PRIVATE /W4 /permissive- /utf-8 /guard:cf /GS)
    target_link_options(PrivateCursorStudio PRIVATE /MANIFEST:NO /DYNAMICBASE /NXCOMPAT /HIGHENTROPYVA /guard:cf)
  else()  # MinGW-w64
    target_compile_options(PrivateCursorStudio PRIVATE -Wall -Wextra)
    target_link_options(PrivateCursorStudio PRIVATE -municode -mwindows -static -static-libgcc -static-libstdc++
                        -Wl,--dynamicbase -Wl,--nxcompat -Wl,--high-entropy-va)
  endif()
endif()

# ---------------------------------------------------------------- Linux application (X11 + Cairo)
if(UNIX AND NOT APPLE)
  find_package(PkgConfig REQUIRED)
  pkg_check_modules(PCS_X11 REQUIRED IMPORTED_TARGET x11 xext cairo)
  add_executable(private-cursor-studio
    src/linux/main.cpp src/linux/lxapp.cpp src/linux/panel.cpp src/linux/draw.cpp src/linux/xsprite.cpp
    src/linux/keymap.cpp src/linux/selftest.cpp)
  target_link_libraries(private-cursor-studio PRIVATE pcs_core PkgConfig::PCS_X11)
  # NOTE: no networking libraries are linked; the app has no networking capability.
  target_compile_options(private-cursor-studio PRIVATE -Wall -Wextra -Wshadow)
  install(TARGETS private-cursor-studio RUNTIME DESTINATION bin)
  add_test(NAME linux_selftest COMMAND private-cursor-studio --selftest)
endif()
