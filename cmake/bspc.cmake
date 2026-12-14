# bspc builds bot navigation (.aas) for maps. The launcher runs it to build
# the Rocket Arena map pack (code/launcher/MapPack.swift), so it ships in the
# launcher's Contents/Helpers. It's built from TTimo/bspc with
# misc/rocket-arena/bspc-macos.patch (Apple Silicon, building leaky maps).

if(NOT BUILD_MACOS_LAUNCHER)
    return()
endif()

include(ExternalProject)

set(BSPC_COMMIT 10d23c5ebd042ddc5d03e17de0f560f5076649dc)
ExternalProject_Add(bspc_build
    URL https://github.com/TTimo/bspc/archive/${BSPC_COMMIT}.tar.gz
    URL_HASH SHA256=84c350b46f3874c32b08789a09cf65814b23a6192df5a238e00d65876ea5ee2e
    DOWNLOAD_EXTRACT_TIMESTAMP ON
    PATCH_COMMAND patch -p1 -s -i ${CMAKE_SOURCE_DIR}/misc/rocket-arena/bspc-macos.patch
    CONFIGURE_COMMAND ${CMAKE_COMMAND} -E touch .deps
    BUILD_COMMAND make release RELEASE_CFLAGS=-O2
        "CC=${CMAKE_C_COMPILER} -fsigned-char -arch arm64 -mmacosx-version-min=${CMAKE_OSX_DEPLOYMENT_TARGET} -Wno-error=implicit-function-declaration"
    BUILD_IN_SOURCE ON
    INSTALL_COMMAND ""
    LOG_BUILD ON
    LOG_OUTPUT_ON_FAILURE ON)
# Not SOURCE_DIR, which would replace the project's own
ExternalProject_Get_Property(bspc_build BINARY_DIR)
set(BSPC_BUILT ${BINARY_DIR}/bspc)

set(BSPC_DESTINATION ${CMAKE_BINARY_DIR}/$<CONFIG>/${MACOS_LAUNCHER_CONTENTS}/Helpers/bspc)
set(BSPC_COMMANDS
    COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/$<CONFIG>/${MACOS_LAUNCHER_CONTENTS}/Helpers
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${BSPC_BUILT} ${BSPC_DESTINATION})
if(NOT "$ENV{APPLE_CERTIFICATE_ID}" STREQUAL "")
    list(APPEND BSPC_COMMANDS COMMAND codesign --force --options runtime --timestamp
        --sign "$ENV{APPLE_CERTIFICATE_ID}" ${BSPC_DESTINATION})
endif()
add_custom_target(bspc ALL ${BSPC_COMMANDS}
    DEPENDS bspc_build
    COMMENT "Copying bspc into the launcher")
