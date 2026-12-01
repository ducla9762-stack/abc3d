# CMake's vcpkg toolchain restores the complete manifest (including CGAL,
# Boost, GMP and MPFR) before configuring any targets. Nothing is downloaded
# by the installed application.
file(READ "${CMAKE_CURRENT_LIST_DIR}/../vcpkg.json" _abc3d_manifest)
string(JSON _abc3d_vcpkg_revision GET "${_abc3d_manifest}" builtin-baseline)
get_filename_component(_abc3d_vcpkg_root
    "${CMAKE_CURRENT_LIST_DIR}/../out/tools/vcpkg-${_abc3d_vcpkg_revision}" ABSOLUTE)
get_filename_component(_abc3d_legacy_toolchain
    "${CMAKE_CURRENT_LIST_DIR}/../vcpkg/scripts/buildsystems/vcpkg.cmake" ABSOLUTE)
if(NOT DEFINED CMAKE_TOOLCHAIN_FILE OR
   CMAKE_TOOLCHAIN_FILE MATCHES "/out/tools/vcpkg-[a-f0-9]+/scripts/buildsystems/vcpkg.cmake$" OR
   CMAKE_TOOLCHAIN_FILE STREQUAL _abc3d_legacy_toolchain)
    find_package(Git REQUIRED)
    # Keep the managed checkout separate from any developer-owned vcpkg tree.
    if(NOT EXISTS "${_abc3d_vcpkg_root}/.git")
        file(MAKE_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}/../out/tools")
        execute_process(COMMAND "${GIT_EXECUTABLE}" clone --filter=blob:none --no-checkout
            https://github.com/microsoft/vcpkg.git "${_abc3d_vcpkg_root}"
            COMMAND_ERROR_IS_FATAL ANY)
    endif()
    if(NOT EXISTS "${_abc3d_vcpkg_root}/scripts/buildsystems/vcpkg.cmake")
        execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${_abc3d_vcpkg_root}"
            checkout --detach "${_abc3d_vcpkg_revision}"
            COMMAND_ERROR_IS_FATAL ANY)
    endif()
    set(CMAKE_TOOLCHAIN_FILE "${_abc3d_vcpkg_root}/scripts/buildsystems/vcpkg.cmake"
        CACHE FILEPATH "vcpkg toolchain" FORCE)
    # vcpkg caches its root independently of CMAKE_TOOLCHAIN_FILE. Clear the old
    # value when migrating a build directory or updating the pinned baseline.
    if(DEFINED Z_VCPKG_ROOT_DIR AND NOT Z_VCPKG_ROOT_DIR STREQUAL _abc3d_vcpkg_root)
        unset(Z_VCPKG_ROOT_DIR CACHE)
        unset(Z_VCPKG_ROOT_DIR)
    endif()
endif()

if(WIN32)
    set(VCPKG_TARGET_TRIPLET x64-windows CACHE STRING "vcpkg target triplet")
    set(VCPKG_HOST_TRIPLET x64-windows CACHE STRING "vcpkg host triplet")
endif()
