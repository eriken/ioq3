# The SwiftUI launcher (code/launcher). It's the app users open: it holds the
# game app, the dedicated server and the game code, and starts the game with
# the game data folder the user picked.

if(NOT BUILD_MACOS_LAUNCHER)
    return()
endif()

enable_language(Swift)

set(LAUNCHER_BINARY launcher)
set(LAUNCHER_ART_DIR ${CMAKE_SOURCE_DIR}/misc/macos/launcher)
set(LAUNCHER_RESOURCES
    ${LAUNCHER_ART_DIR}/AppIcon.icns
    ${LAUNCHER_ART_DIR}/Emblem.png
    ${LAUNCHER_ART_DIR}/Background.jpg)

file(GLOB LAUNCHER_SOURCES CONFIGURE_DEPENDS ${SOURCE_DIR}/launcher/*.swift)

add_executable(${LAUNCHER_BINARY} MACOSX_BUNDLE ${LAUNCHER_SOURCES})

set(MACOS_APP_BUNDLE_NAME ${CLIENT_NAME})
set(MACOS_APP_EXECUTABLE_NAME ${CLIENT_NAME})
set(MACOS_APP_GUI_IDENTIFIER ${MACOS_BUNDLE_ID})
set(MACOS_APP_ICON_FILE AppIcon.icns)
set(MACOS_APP_SHORT_VERSION_STRING ${MACOS_APP_VERSION})
set(MACOS_APP_BUNDLE_VERSION ${MACOS_APP_VERSION})
set(MACOS_APP_DEPLOYMENT_TARGET ${CMAKE_OSX_DEPLOYMENT_TARGET})
set(MACOS_APP_COPYRIGHT ${COPYRIGHT})
macos_url_types(MACOS_APP_PLIST_URL_TYPES)

configure_file(${CMAKE_SOURCE_DIR}/cmake/Info.plist.in
    ${CMAKE_BINARY_DIR}/launcher-Info.plist @ONLY)

set_target_properties(${LAUNCHER_BINARY} PROPERTIES
    OUTPUT_NAME ${CLIENT_NAME}
    MACOSX_BUNDLE_INFO_PLIST ${CMAKE_BINARY_DIR}/launcher-Info.plist
    Swift_LANGUAGE_VERSION 5
    INTERPROCEDURAL_OPTIMIZATION FALSE)

set_output_dirs(${LAUNCHER_BINARY})

# In whole-module mode swiftc writes its dependency file next to the
# executable; it doesn't belong in the bundle
add_custom_command(TARGET ${LAUNCHER_BINARY} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E rm -f "$<TARGET_FILE:${LAUNCHER_BINARY}>.d")

# The icon and artwork (drawn by misc/macos/launcher/make-art.swift). Not
# MACOSX_PACKAGE_LOCATION: Ninja never runs that copy for a Swift target
add_custom_command(TARGET ${LAUNCHER_BINARY} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy ${LAUNCHER_RESOURCES}
        "$<TARGET_BUNDLE_CONTENT_DIR:${LAUNCHER_BINARY}>/Resources/")

# Everything else goes inside the launcher's bundle, so build it first (and
# sign it first; see codesign in cmake/platforms/macos.cmake)
get_directory_property(ALL_TARGETS DIRECTORY ${CMAKE_SOURCE_DIR} BUILDSYSTEM_TARGETS)
foreach(OTHER_TARGET IN LISTS ALL_TARGETS)
    get_target_property(OTHER_TYPE ${OTHER_TARGET} TYPE)
    if(NOT OTHER_TARGET STREQUAL LAUNCHER_BINARY AND NOT OTHER_TYPE STREQUAL "INTERFACE_LIBRARY"
       AND NOT OTHER_TYPE STREQUAL "STATIC_LIBRARY" AND NOT OTHER_TYPE STREQUAL "OBJECT_LIBRARY")
        add_dependencies(${LAUNCHER_BINARY} ${OTHER_TARGET})
    endif()
endforeach()
