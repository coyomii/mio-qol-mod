cmake_minimum_required(VERSION 3.20)

project(MioQolMod VERSION 1.3.30 LANGUAGES CXX)

option(MIO_QOL_BUILD_PERSONAL_FULL_INSTALLER
    "Build a local-only installer with user-supplied Loader/API binaries" OFF)
set(MIO_QOL_RUNTIME_ROOT "" CACHE PATH
    "Existing MIO directory containing the Loader and Modding API")

if(WIN32)
    enable_language(RC)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build static dependencies" FORCE)
add_subdirectory(third_party/minhook-1.3.4 EXCLUDE_FROM_ALL)

add_library(mio-qol MODULE
    src/charm_texts.cpp
    src/game_hooks.cpp
    src/mod.cpp
    src/runtime.cpp
)

target_include_directories(mio-qol PRIVATE src)

target_compile_definitions(mio-qol PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    UNICODE
    _UNICODE
)

target_link_libraries(mio-qol PRIVATE
    minhook
    user32
)

if(MSVC)
    target_compile_options(mio-qol PRIVATE /W4 /permissive- /utf-8 /EHsc)
    set_property(TARGET mio-qol PROPERTY
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

set_target_properties(mio-qol PROPERTIES
    PREFIX ""
    SUFFIX ".dll"
    OUTPUT_NAME "mio-qol"
)

if(WIN32)
    set(INSTALLER_RESOURCE "${CMAKE_CURRENT_BINARY_DIR}/installer_payload.rc")
    add_custom_command(
        OUTPUT "${INSTALLER_RESOURCE}"
        COMMAND "${CMAKE_COMMAND}"
            "-DINPUT_DLL=$<TARGET_FILE:mio-qol>"
            "-DINPUT_JSON=${CMAKE_CURRENT_SOURCE_DIR}/mod.json"
            "-DTEMPLATE=${CMAKE_CURRENT_SOURCE_DIR}/installer/installer.rc.in"
            "-DOUTPUT=${INSTALLER_RESOURCE}"
            "-DPROJECT_VERSION=${PROJECT_VERSION}"
            "-DPROJECT_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}"
            "-DPROJECT_VERSION_MINOR=${PROJECT_VERSION_MINOR}"
            "-DPROJECT_VERSION_PATCH=${PROJECT_VERSION_PATCH}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/installer/generate_resources.cmake"
        DEPENDS
            mio-qol
            "${CMAKE_CURRENT_SOURCE_DIR}/mod.json"
            "${CMAKE_CURRENT_SOURCE_DIR}/installer/installer.rc.in"
            "${CMAKE_CURRENT_SOURCE_DIR}/installer/generate_resources.cmake"
        VERBATIM
    )
    set_source_files_properties("${INSTALLER_RESOURCE}" PROPERTIES GENERATED TRUE)

    set(INSTALLER_MANIFEST "${CMAKE_CURRENT_BINARY_DIR}/installer.manifest")
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/installer/installer.manifest"
        "${INSTALLER_MANIFEST}" @ONLY
    )

    add_executable(mio-qol-installer WIN32
        installer/installer.cpp
        "${INSTALLER_RESOURCE}"
    )
    target_include_directories(mio-qol-installer PRIVATE installer)
    target_compile_definitions(mio-qol-installer PRIVATE
        WIN32_LEAN_AND_MEAN
        NOMINMAX
        UNICODE
        _UNICODE
        MIO_QOL_VERSION=L"${PROJECT_VERSION}"
        MIO_QOL_VERSION_A="${PROJECT_VERSION}"
    )
    target_link_libraries(mio-qol-installer PRIVATE
        advapi32
        bcrypt
        comctl32
        ole32
        shell32
        winhttp
    )
    target_link_options(mio-qol-installer PRIVATE
        "/MANIFESTUAC:level='requireAdministrator' uiAccess='false'"
        "/MANIFESTINPUT:${INSTALLER_MANIFEST}"
    )
    set_property(TARGET mio-qol-installer APPEND PROPERTY LINK_DEPENDS
        "${INSTALLER_MANIFEST}")
    if(MSVC)
        target_compile_options(mio-qol-installer PRIVATE /W4 /permissive- /utf-8 /EHsc)
        set_property(TARGET mio-qol-installer PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
    set_target_properties(mio-qol-installer PROPERTIES
        OUTPUT_NAME "MIO-QoL-Installer-v${PROJECT_VERSION}"
    )

    if(MIO_QOL_BUILD_PERSONAL_FULL_INSTALLER)
        if(NOT MIO_QOL_RUNTIME_ROOT)
            message(FATAL_ERROR
                "MIO_QOL_RUNTIME_ROOT is required for the personal installer")
        endif()

        set(PERSONAL_INSTALLER_RESOURCE
            "${CMAKE_CURRENT_BINARY_DIR}/installer_payload_personal.rc")
        set(RUNTIME_LOADER "${MIO_QOL_RUNTIME_ROOT}/winhttp.dll")
        set(RUNTIME_API_ROOT
            "${MIO_QOL_RUNTIME_ROOT}/mods/mio-modding-api")
        set(RUNTIME_FILES
            "${RUNTIME_LOADER}"
            "${RUNTIME_API_ROOT}/mio-modding-api.dll"
            "${RUNTIME_API_ROOT}/mod.json"
            "${RUNTIME_API_ROOT}/methods.json"
            "${RUNTIME_API_ROOT}/structs.json"
            "${RUNTIME_API_ROOT}/variables.json"
        )
        foreach(RUNTIME_FILE IN LISTS RUNTIME_FILES)
            if(NOT EXISTS "${RUNTIME_FILE}")
                message(FATAL_ERROR "Personal installer input missing: ${RUNTIME_FILE}")
            endif()
        endforeach()

        add_custom_command(
            OUTPUT "${PERSONAL_INSTALLER_RESOURCE}"
            COMMAND "${CMAKE_COMMAND}"
                "-DINPUT_DLL=$<TARGET_FILE:mio-qol>"
                "-DINPUT_JSON=${CMAKE_CURRENT_SOURCE_DIR}/mod.json"
                "-DINPUT_LOADER=${RUNTIME_LOADER}"
                "-DINPUT_API_DLL=${RUNTIME_API_ROOT}/mio-modding-api.dll"
                "-DINPUT_API_JSON=${RUNTIME_API_ROOT}/mod.json"
                "-DINPUT_METHODS=${RUNTIME_API_ROOT}/methods.json"
                "-DINPUT_STRUCTS=${RUNTIME_API_ROOT}/structs.json"
                "-DINPUT_VARIABLES=${RUNTIME_API_ROOT}/variables.json"
                "-DTEMPLATE=${CMAKE_CURRENT_SOURCE_DIR}/installer/installer.full.rc.in"
                "-DOUTPUT=${PERSONAL_INSTALLER_RESOURCE}"
                "-DPROJECT_VERSION=${PROJECT_VERSION}"
                "-DPROJECT_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}"
                "-DPROJECT_VERSION_MINOR=${PROJECT_VERSION_MINOR}"
                "-DPROJECT_VERSION_PATCH=${PROJECT_VERSION_PATCH}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/installer/generate_full_resources.cmake"
            DEPENDS
                mio-qol
                "${CMAKE_CURRENT_SOURCE_DIR}/mod.json"
                ${RUNTIME_FILES}
                "${CMAKE_CURRENT_SOURCE_DIR}/installer/installer.full.rc.in"
                "${CMAKE_CURRENT_SOURCE_DIR}/installer/generate_full_resources.cmake"
            VERBATIM
        )
        set_source_files_properties("${PERSONAL_INSTALLER_RESOURCE}"
            PROPERTIES GENERATED TRUE)

        add_executable(mio-qol-personal-installer WIN32
            installer/installer.cpp
            "${PERSONAL_INSTALLER_RESOURCE}"
        )
        target_include_directories(mio-qol-personal-installer PRIVATE installer)
        target_compile_definitions(mio-qol-personal-installer PRIVATE
            WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE
            MIO_QOL_BUNDLE_RUNTIME=1
            MIO_QOL_VERSION=L"${PROJECT_VERSION}"
            MIO_QOL_VERSION_A="${PROJECT_VERSION}"
        )
        target_link_libraries(mio-qol-personal-installer PRIVATE
            advapi32 bcrypt comctl32 ole32 shell32 winhttp)
        target_link_options(mio-qol-personal-installer PRIVATE
            "/MANIFESTUAC:level='requireAdministrator' uiAccess='false'"
            "/MANIFESTINPUT:${INSTALLER_MANIFEST}"
        )
        set_property(TARGET mio-qol-personal-installer APPEND PROPERTY LINK_DEPENDS
            "${INSTALLER_MANIFEST}")
        if(MSVC)
            target_compile_options(mio-qol-personal-installer PRIVATE
                /W4 /permissive- /utf-8 /EHsc)
            set_property(TARGET mio-qol-personal-installer PROPERTY
                MSVC_RUNTIME_LIBRARY
                "MultiThreaded$<$<CONFIG:Debug>:Debug>")
        endif()
        set_target_properties(mio-qol-personal-installer PROPERTIES
            OUTPUT_NAME
                "MIO-QoL-Personal-Full-Installer-v${PROJECT_VERSION}"
        )
    endif()
endif()
