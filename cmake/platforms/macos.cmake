# macOS specific settings

if(NOT APPLE)
    return()
endif()

option(BUILD_MACOS_APP "Deploy as a macOS .app" ON)

enable_language(OBJC)

list(APPEND SYSTEM_PLATFORM_SOURCES ${SOURCE_DIR}/sys/sys_osx.m)

list(APPEND COMMON_LIBRARIES "-framework Cocoa")
list(APPEND CLIENT_LIBRARIES "-framework IOKit")

set(CMAKE_OSX_DEPLOYMENT_TARGET 11.0)

# Bundle versions are plain numbers: a release tag's "v1.0.0" becomes "1.0.0"
string(REGEX REPLACE "^v" "" MACOS_APP_VERSION "${PRODUCT_VERSION}")
set(CMAKE_OSX_ARCHITECTURES arm64)

option(BUILD_MACOS_LAUNCHER "Wrap everything in a SwiftUI launcher app" ON)

if(BUILD_MACOS_LAUNCHER AND NOT (BUILD_MACOS_APP AND BUILD_CLIENT))
    set(BUILD_MACOS_LAUNCHER OFF)
endif()
if(BUILD_MACOS_LAUNCHER AND NOT CMAKE_GENERATOR MATCHES "Ninja|Xcode")
    message(WARNING "The launcher is Swift, which CMake only builds with the "
        "Ninja or Xcode generators (cmake -G Ninja). Building without it.")
    set(BUILD_MACOS_LAUNCHER OFF)
endif()

# Output folders, relative to build/<config>. With the launcher, everything
# lives in its bundle: the game app in Contents/Helpers, the dedicated server
# next to the launcher in Contents/MacOS and the game code in
# Contents/Resources, which the engine uses as its base path.
if(BUILD_MACOS_LAUNCHER)
    set(MACOS_LAUNCHER_CONTENTS ${CLIENT_NAME}.app/Contents)
    set(CLIENT_OUTPUT_PREFIX ${MACOS_LAUNCHER_CONTENTS}/Helpers/)
    set(SERVER_OUTPUT_PREFIX ${MACOS_LAUNCHER_CONTENTS}/MacOS/)
    set(GAME_OUTPUT_PREFIX ${MACOS_LAUNCHER_CONTENTS}/Resources/)
endif()

if(BUILD_MACOS_APP)
    set(CLIENT_EXECUTABLE_OPTIONS MACOSX_BUNDLE)
    list(APPEND POST_CONFIGURE_FUNCTIONS finish_macos_app)
endif()

# The CFBundleURLTypes entry for PROTOCOL_HANDLER_SCHEME links
function(macos_url_types OUT)
    if(PROTOCOL_HANDLER_SCHEME)
        set(${OUT}
        "<key>CFBundleURLTypes</key>
        <array>
            <dict>
                <key>CFBundleURLName</key>
                <string>${CLIENT_NAME}</string>
                <key>CFBundleURLSchemes</key>
                <array>
                    <string>${PROTOCOL_HANDLER_SCHEME}</string>
                </array>
            </dict>
        </array>" PARENT_SCOPE)
    else()
        set(${OUT} "" PARENT_SCOPE)
    endif()
endfunction()

function(finish_macos_app)
    get_filename_component(MACOS_ICON_FILE ${MACOS_ICON_PATH} NAME)

    set(MACOS_APP_BUNDLE_NAME ${CLIENT_NAME})
    set(MACOS_APP_EXECUTABLE_NAME ${CLIENT_BINARY})
    set(MACOS_APP_GUI_IDENTIFIER ${MACOS_BUNDLE_ID})
    if(BUILD_MACOS_LAUNCHER)
        # The launcher owns the main identifier and the URL scheme
        set(MACOS_APP_GUI_IDENTIFIER ${MACOS_BUNDLE_ID}.engine)
    endif()
    set(MACOS_APP_ICON_FILE ${MACOS_ICON_FILE})
    set(MACOS_APP_SHORT_VERSION_STRING ${MACOS_APP_VERSION})
    set(MACOS_APP_BUNDLE_VERSION ${MACOS_APP_VERSION})
    set(MACOS_APP_DEPLOYMENT_TARGET ${CMAKE_OSX_DEPLOYMENT_TARGET})
    set(MACOS_APP_COPYRIGHT ${COPYRIGHT})

    macos_url_types(MACOS_APP_PLIST_URL_TYPES)
    if(BUILD_MACOS_LAUNCHER)
        set(MACOS_APP_PLIST_URL_TYPES "")
    endif()

    configure_file(${CMAKE_SOURCE_DIR}/cmake/Info.plist.in
        ${CMAKE_BINARY_DIR}/Info.plist @ONLY)

    set_target_properties(${CLIENT_BINARY} PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST ${CMAKE_BINARY_DIR}/Info.plist)

    set(RESOURCES_DIR $<TARGET_FILE_DIR:${CLIENT_BINARY}>/../Resources)
    add_custom_command(TARGET ${CLIENT_BINARY} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory ${RESOURCES_DIR}
        COMMAND ${CMAKE_COMMAND} -E copy ${MACOS_ICON_PATH} ${RESOURCES_DIR})

    if(BUILD_RENDERER_VULKAN AND USE_INTERNAL_MOLTENVK)
        # MoltenVK is Apache-2.0 licensed; ship its license with it
        add_custom_command(TARGET ${CLIENT_BINARY} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy
                ${SOURCE_DIR}/thirdparty/libs/macos/MoltenVK-LICENSE.txt ${RESOURCES_DIR})
    endif()

    if(USE_RENDERER_DLOPEN)
        set(MACOS_APP_BINARY_DIR ${CLIENT_OUTPUT_PREFIX}${CLIENT_BINARY}.app/Contents/MacOS)

        if(BUILD_RENDERER_VULKAN)
            set_output_dirs(${RENDERER_VULKAN_BINARY} SUBDIRECTORY ${MACOS_APP_BINARY_DIR})
            add_dependencies(${CLIENT_BINARY} ${RENDERER_VULKAN_BINARY})
        endif()
    endif()
endfunction()

# Code signing for distribution. Set APPLE_CERTIFICATE_ID to a signing
# identity in the keychain (e.g. "Developer ID Application") when configuring;
# see docs/macos-codesign-notarization.txt.
if(NOT "$ENV{APPLE_CERTIFICATE_ID}" STREQUAL "")
    list(APPEND POST_CONFIGURE_FUNCTIONS codesign)

    function(codesign)
        # Hardened runtime and a secure timestamp are required for notarization
        set(CODESIGN codesign --force --options runtime --timestamp
            --sign "$ENV{APPLE_CERTIFICATE_ID}")

        get_directory_property(INSTALL_TARGETS DIRECTORY
            ${CMAKE_SOURCE_DIR} BUILDSYSTEM_TARGETS)

        # Sign every installed binary on its own: the server, the game
        # modules and the renderer
        foreach(INSTALL_TARGET IN LISTS INSTALL_TARGETS)
            get_target_property(DESTINATION ${INSTALL_TARGET} INSTALL_DESTINATION)
            if(NOT DESTINATION OR INSTALL_TARGET STREQUAL CLIENT_BINARY
               OR INSTALL_TARGET STREQUAL LAUNCHER_BINARY)
                continue()
            endif()

            add_custom_command(TARGET ${INSTALL_TARGET} POST_BUILD
                COMMAND ${CODESIGN} "$<TARGET_FILE:${INSTALL_TARGET}>"
                COMMENT "Code signing $<TARGET_FILE_NAME:${INSTALL_TARGET}>")
        endforeach()

        if(TARGET ${CLIENT_BINARY})
            # Sign the bundled libraries first, then seal the app around them.
            # The renderer is its own target, already signed above.
            set(APP_MACOS_DIR $<TARGET_BUNDLE_CONTENT_DIR:${CLIENT_BINARY}>/MacOS)
            foreach(LIBRARY IN LISTS CLIENT_DEPLOY_LIBRARIES)
                get_filename_component(LIBRARY_NAME ${LIBRARY} NAME)
                add_custom_command(TARGET ${CLIENT_BINARY} POST_BUILD
                    COMMAND ${CODESIGN} "${APP_MACOS_DIR}/${LIBRARY_NAME}"
                    COMMENT "Code signing ${LIBRARY_NAME}")
            endforeach()

            add_custom_command(TARGET ${CLIENT_BINARY} POST_BUILD
                COMMAND ${CODESIGN}
                    --entitlements ${CMAKE_SOURCE_DIR}/cmake/entitlements.plist
                    "$<TARGET_BUNDLE_DIR:${CLIENT_BINARY}>"
                COMMENT "Code signing ${CLIENT_BINARY}.app")
        endif()

        if(TARGET ${LAUNCHER_BINARY})
            # Last, seal the launcher around everything inside it. It depends
            # on every other target, so they're built and signed by now.
            add_custom_command(TARGET ${LAUNCHER_BINARY} POST_BUILD
                COMMAND ${CODESIGN} "$<TARGET_BUNDLE_DIR:${LAUNCHER_BINARY}>"
                COMMENT "Code signing the launcher, ${CLIENT_NAME}.app")
        endif()
    endfunction()
endif()

set(CPACK_GENERATOR "DragNDrop")

set(CPACK_DMG_VOLUME_NAME "${PROJECT_NAME} Installer")
set(CPACK_DMG_BACKGROUND_IMAGE "${CMAKE_SOURCE_DIR}/misc/macos/macos-dmg-background.png")
if(BUILD_MACOS_LAUNCHER)
    # One self-contained app, dragged straight to Applications
    set(CPACK_DMG_SUBDIRECTORY "")
else()
    set(CPACK_DMG_SUBDIRECTORY "${CLIENT_NAME}")
endif()

configure_file(
  "${CMAKE_SOURCE_DIR}/misc/macos/macos-dmg-setup.applescript.in"
  "${CMAKE_BINARY_DIR}/macos-dmg-setup.applescript"
  @ONLY
)

set(CPACK_DMG_DS_STORE_SETUP_SCRIPT "${CMAKE_BINARY_DIR}/macos-dmg-setup.applescript")
