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
set(CMAKE_OSX_ARCHITECTURES arm64)

if(BUILD_MACOS_APP)
    set(CLIENT_EXECUTABLE_OPTIONS MACOSX_BUNDLE)
    list(APPEND POST_CONFIGURE_FUNCTIONS finish_macos_app)
endif()

function(finish_macos_app)
    get_filename_component(MACOS_ICON_FILE ${MACOS_ICON_PATH} NAME)

    set(MACOS_APP_BUNDLE_NAME ${CLIENT_NAME})
    set(MACOS_APP_EXECUTABLE_NAME ${CLIENT_BINARY})
    set(MACOS_APP_GUI_IDENTIFIER ${MACOS_BUNDLE_ID})
    set(MACOS_APP_ICON_FILE ${MACOS_ICON_FILE})
    set(MACOS_APP_SHORT_VERSION_STRING ${PRODUCT_VERSION})
    set(MACOS_APP_BUNDLE_VERSION ${PRODUCT_VERSION})
    set(MACOS_APP_DEPLOYMENT_TARGET ${CMAKE_OSX_DEPLOYMENT_TARGET})
    set(MACOS_APP_COPYRIGHT ${COPYRIGHT})

    if(PROTOCOL_HANDLER_SCHEME)
        set(MACOS_APP_PLIST_URL_TYPES
        "<key>CFBundleURLTypes</key>
        <array>
            <dict>
                <key>CFBundleURLName</key>
                <string>${MACOS_APP_BUNDLE_NAME}</string>
                <key>CFBundleURLSchemes</key>
                <array>
                    <string>${PROTOCOL_HANDLER_SCHEME}</string>
                </array>
            </dict>
        </array>")
    else()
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
        set(MACOS_APP_BINARY_DIR ${CLIENT_BINARY}.app/Contents/MacOS)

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

        # Sign every installed binary on its own; the server and game modules
        # sit next to the app, the renderer inside it
        foreach(INSTALL_TARGET IN LISTS INSTALL_TARGETS)
            get_target_property(DESTINATION ${INSTALL_TARGET} INSTALL_DESTINATION)
            if(NOT DESTINATION OR INSTALL_TARGET STREQUAL CLIENT_BINARY)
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
    endfunction()
endif()

set(CPACK_GENERATOR "DragNDrop")

set(CPACK_DMG_VOLUME_NAME "${PROJECT_NAME} Installer")
set(CPACK_DMG_BACKGROUND_IMAGE "${CMAKE_SOURCE_DIR}/misc/macos/macos-dmg-background.png")
set(CPACK_DMG_SUBDIRECTORY "${CLIENT_NAME}")

configure_file(
  "${CMAKE_SOURCE_DIR}/misc/macos/macos-dmg-setup.applescript.in"
  "${CMAKE_BINARY_DIR}/macos-dmg-setup.applescript"
  @ONLY
)

set(CPACK_DMG_DS_STORE_SETUP_SCRIPT "${CMAKE_BINARY_DIR}/macos-dmg-setup.applescript")
