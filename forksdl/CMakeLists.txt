# This file is part of ASS.
#
# ASS is free software: you can redistribute it and/or modify it under the terms of the Affero GNU
# General Public License as published by the Free Software Foundation, either version 3 of the
# License, or (at your option) any later version.
#
# ASS is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even
# the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the Affero GNU
# General Public License for more details.
#
# You should have received a copy of the Affero GNU General Public License along with ASS.
# If not, see <https://www.gnu.org/licenses/>
#
# Copyright 2026 ludolpif <ludolpif@ass-project.org> and ASS contributors.

cmake_minimum_required(VERSION 3.20)

file(READ "${CMAKE_CURRENT_SOURCE_DIR}/../VERSION" PROJECT_VER)
string(STRIP "${PROJECT_VER}" PROJECT_VER)
project(forksdl VERSION ${PROJECT_VER} LANGUAGES C)

if(APPLE)
    enable_language(OBJC)
endif()

option(FORKSDL_SHARED "Build forksdl as a shared library instead of PIC static library" ON)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_C_VISIBILITY_PRESET hidden)

# Locate SDL3 (staged ass-sdl framework/prefix, CMake config, or pkg-config)
if(APPLE)
    find_library(SDL3_FRAMEWORK SDL3
        PATHS "${CMAKE_INSTALL_PREFIX}"
        NO_DEFAULT_PATH
    )
    if(NOT SDL3_FRAMEWORK)
        find_library(SDL3_FRAMEWORK SDL3)
    endif()
    if(SDL3_FRAMEWORK)
        add_library(forksdl_sdl3 INTERFACE)
        target_include_directories(forksdl_sdl3 INTERFACE "${SDL3_FRAMEWORK}/Headers")
        target_link_libraries(forksdl_sdl3 INTERFACE "${SDL3_FRAMEWORK}")
        set(FORKSDL_SDL3_TARGET forksdl_sdl3)
    endif()
endif()
if(NOT DEFINED FORKSDL_SDL3_TARGET)
    find_package(SDL3 QUIET)
    if(NOT SDL3_FOUND)
        find_package(PkgConfig REQUIRED)
        pkg_check_modules(SDL3 REQUIRED IMPORTED_TARGET sdl3)
        set(FORKSDL_SDL3_TARGET PkgConfig::SDL3)
    else()
        set(FORKSDL_SDL3_TARGET SDL3::SDL3)
    endif()
endif()

set(FORKSDL_SOURCES
    src/FSDL_ext.c
    src/SDL_hashtable.c
    src/gpu/SDL_gpu.c
)

if(UNIX AND NOT APPLE)
    find_package(Vulkan REQUIRED)
    list(APPEND FORKSDL_SOURCES src/gpu/vulkan/SDL_gpu_vulkan.c)
elseif(APPLE)
    set(METAL_BLIT_H "${CMAKE_CURRENT_SOURCE_DIR}/src/gpu/metal/Metal_Blit.h")
    if(NOT EXISTS "${METAL_BLIT_H}")
        add_custom_command(
            OUTPUT "${METAL_BLIT_H}"
            COMMAND /bin/sh -c "if xcrun -sdk iphoneos --show-sdk-path >/dev/null 2>&1 && xcrun -sdk appletvos --show-sdk-path >/dev/null 2>&1; then bash '${CMAKE_CURRENT_SOURCE_DIR}/src/gpu/metal/compile_shaders.sh'; else set -e; cd '${CMAKE_CURRENT_SOURCE_DIR}/src/gpu/metal'; rm -f Metal_Blit.h; for s in FullscreenVert BlitFrom2D BlitFrom2DArray BlitFrom3D BlitFromCube BlitFromCubeArray; do xcrun -sdk macosx metal -c -std=macos-metal2.0 -mmacosx-version-min=10.11 -Wall -O3 -D COMPILE_\$s -o \$s.air Metal_Blit.metal; xcrun -sdk macosx metallib -o \$s.metallib \$s.air; xxd -i \$s.metallib | sed 's/^unsigned /const unsigned /' >> Metal_Blit.h; rm -f \$s.air \$s.metallib; done; fi"
            DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/gpu/metal/Metal_Blit.metal"
                    "${CMAKE_CURRENT_SOURCE_DIR}/src/gpu/metal/compile_shaders.sh"
            COMMENT "Generating Metal_Blit.h via compile_shaders.sh"
            VERBATIM
        )
        list(APPEND FORKSDL_SOURCES "${METAL_BLIT_H}")
    endif()
    list(APPEND FORKSDL_SOURCES src/gpu/metal/SDL_gpu_metal.m)
    set_source_files_properties(src/gpu/metal/SDL_gpu_metal.m PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
elseif(WIN32)
    set(D3D12_BLIT_H "${CMAKE_CURRENT_SOURCE_DIR}/src/gpu/d3d12/D3D12_Blit.h")
    if(NOT EXISTS "${D3D12_BLIT_H}")
        file(GLOB _WIN_SDK_DXC_DIRS "C:/Program Files (x86)/Windows Kits/10/bin/*/x64")
        list(SORT _WIN_SDK_DXC_DIRS ORDER DESCENDING)
        find_program(DXC_EXECUTABLE NAMES dxc dxc.exe HINTS ${_WIN_SDK_DXC_DIRS})
        if(NOT DXC_EXECUTABLE)
            message(FATAL_ERROR "dxc.exe not found; required by src/gpu/d3d12/compile_shaders.bat to generate D3D12_Blit.h")
        endif()
        get_filename_component(_DXC_DIR "${DXC_EXECUTABLE}" DIRECTORY)
        file(TO_NATIVE_PATH "${_DXC_DIR}" DXC_DIR_NATIVE)
        file(TO_NATIVE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/src/gpu/d3d12/compile_shaders.bat" COMPILE_BAT_NATIVE)
        add_custom_command(
            OUTPUT "${D3D12_BLIT_H}"
            COMMAND "${CMAKE_COMMAND}" -E env "--modify" "PATH=path_list_prepend:${DXC_DIR_NATIVE}" cmd /c "${COMPILE_BAT_NATIVE}"
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/src/gpu/d3d12"
            DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/gpu/d3d12/D3D_Blit.hlsl"
                    "${CMAKE_CURRENT_SOURCE_DIR}/src/gpu/d3d12/compile_shaders.bat"
            COMMENT "Generating D3D12_Blit.h via compile_shaders.bat"
            VERBATIM
        )
        list(APPEND FORKSDL_SOURCES "${D3D12_BLIT_H}")
    endif()
    list(APPEND FORKSDL_SOURCES src/gpu/d3d12/SDL_gpu_d3d12.c)
endif()

if(FORKSDL_SHARED)
    add_library(forksdl SHARED ${FORKSDL_SOURCES})
    if(WIN32)
        target_compile_definitions(forksdl PRIVATE DLL_EXPORT)
    endif()
else()
    add_library(forksdl STATIC ${FORKSDL_SOURCES})
endif()

target_include_directories(forksdl
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/src/gpu
)

target_link_libraries(forksdl PUBLIC ${FORKSDL_SDL3_TARGET})

if(UNIX AND NOT APPLE)
    target_include_directories(forksdl PRIVATE ${Vulkan_INCLUDE_DIRS})
    target_compile_options(forksdl PRIVATE -Wno-unused-parameter)
elseif(APPLE)
    target_link_libraries(forksdl PUBLIC "-framework Metal" "-framework QuartzCore" "-framework Foundation" "-framework CoreGraphics" "-framework IOSurface")
    target_compile_options(forksdl PRIVATE -Wno-unused-parameter)
endif()

include(GNUInstallDirs)

install(TARGETS forksdl
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
install(DIRECTORY include/forksdl DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/forksdl.pc.in
    ${CMAKE_CURRENT_BINARY_DIR}/forksdl.pc
    @ONLY
)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/forksdl.pc
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig
)

include(CTest)
if(BUILD_TESTING)
    add_executable(forksdl_tests tests/test_forksdl.c)
    target_link_libraries(forksdl_tests PRIVATE forksdl)
    add_test(NAME forksdl_tests_cpu COMMAND forksdl_tests --cpu)
    add_test(NAME forksdl_tests_gpu COMMAND forksdl_tests --gpu)
    set_tests_properties(forksdl_tests_gpu PROPERTIES LABELS "gpu")

    add_executable(forksdl_tests_stress tests/test_forksdl_stress.c)
    target_link_libraries(forksdl_tests_stress PRIVATE forksdl)
    add_test(NAME forksdl_tests_stress COMMAND forksdl_tests_stress)
    set_tests_properties(forksdl_tests_stress PROPERTIES LABELS "stress")
endif()
