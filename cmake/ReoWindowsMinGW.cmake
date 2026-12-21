# Windows x64 built from source with the pinned LLVM/MinGW UCRT toolchain
# (tools/windows/build.py), the same compiler Windows release kits use. The
# Visual Studio developer build keeps its MSVC .lib layout in recomp/CMakeLists.txt.
if(NOT CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64|amd64")
    message(FATAL_ERROR "The Windows source build targets x86-64")
endif()
set(PS2RECOMP_LIBS
    "${PS2RECOMP_BUILD}/ps2xRuntime/libps2_runtime.a"
    "${PS2RECOMP_BUILD}/_deps/raylib-build/raylib/libraylib.a"
    "${PS2RECOMP_BUILD}/_deps/fmt-build/libfmt.a"
    "${PS2RECOMP_BUILD}/_deps/libdwarf-build/src/lib/libdwarf/libdwarf.a")
foreach(_reo_mingw_library IN LISTS PS2RECOMP_LIBS)
    if(NOT EXISTS "${_reo_mingw_library}")
        message(FATAL_ERROR "PS2Recomp library missing (build ps2_runtime first): ${_reo_mingw_library}")
    endif()
endforeach()
list(APPEND PS2RECOMP_LIBS dbghelp psapi bcrypt)
# Modern camera: a Release build of game/native (room camera, analog control and input
# owners and their dependencies). Empty builds the game without the camera.
set(REO_WINDOWS_NATIVE_DIR "" CACHE PATH "game/native build linked for the modern camera")
# Generated guest code and the runtime use SSE4.1 and match the release kits' flags.
set(REO_MINGW_GAME_OPTIONS -O2 -msse4.1 -fms-extensions -fno-fast-math -ffp-contract=off
    -fno-strict-aliasing -fwrapv -Wno-everything "-Wa,-mbig-obj")
