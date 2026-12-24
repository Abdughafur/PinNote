cmake_minimum_required(VERSION 3.28)

project(PinNote
    VERSION 0.2.1
    DESCRIPTION "Lightweight sticky notes for the Linux desktop"
    HOMEPAGE_URL "https://github.com/Abdughafur/PinNote"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets Sql Network Test)
qt_standard_project_setup()

# ---------------------------------------------------------------------------
# Core: models, tags, database, services and IPC (no GUI dependency)
# ---------------------------------------------------------------------------
add_library(pinnote_core STATIC
    src/core/AppPaths.cpp
    src/database/DatabaseError.cpp
    src/models/Note.cpp
    src/database/NoteRepository.cpp
    src/services/NoteService.cpp
    src/services/NoteCleanupService.cpp
    src/settings/AppSettings.cpp
    src/tags/TagRegistry.cpp
    src/ipc/ChangeNotifier.cpp
    include/pinnote/core/AppPaths.h
    include/pinnote/models/Note.h
    include/pinnote/database/DatabaseError.h
    include/pinnote/database/NoteRepository.h
    include/pinnote/services/NoteService.h
    include/pinnote/services/NoteCleanupService.h
    include/pinnote/settings/AppSettings.h
    include/pinnote/tags/TagRegistry.h
    include/pinnote/ipc/ChangeNotifier.h
)
target_include_directories(pinnote_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(pinnote_core PUBLIC Qt6::Core Qt6::Sql Qt6::Network)
target_compile_options(pinnote_core PRIVATE -Wall -Wextra -Wpedantic)

# ---------------------------------------------------------------------------
# Application
# ---------------------------------------------------------------------------
qt_add_executable(pinnote
    src/main.cpp
    src/ui/HubWindow.cpp
    src/ui/NoteWindow.cpp
    src/ui/SettingsDialog.cpp
    src/ui/ThemeManager.cpp
    include/pinnote/ui/HubWindow.h
    include/pinnote/ui/NoteWindow.h
    include/pinnote/ui/SettingsDialog.h
    include/pinnote/ui/ThemeManager.h
)
qt_add_resources(pinnote "pinnote_assets"
    PREFIX "/"
    BASE "resources"
    FILES
        resources/styles/app.qss
        resources/icons/pinnote.svg
        resources/icons/png/pinnote-16.png
        resources/icons/png/pinnote-24.png
        resources/icons/png/pinnote-32.png
        resources/icons/png/pinnote-48.png
        resources/icons/png/pinnote-64.png
        resources/icons/png/pinnote-128.png
        resources/icons/png/pinnote-256.png
)
target_link_libraries(pinnote PRIVATE pinnote_core Qt6::Widgets Qt6::Gui)
target_compile_options(pinnote PRIVATE -Wall -Wextra)
target_compile_definitions(pinnote PRIVATE
    PINNOTE_VERSION="${PROJECT_VERSION}"
    PINNOTE_APP_NAME="PinNote"
)

# ---------------------------------------------------------------------------
# Command line tools: pn, pn-new, pn-help (one shared runner)
# ---------------------------------------------------------------------------
add_executable(pn
    src/cli/main.cpp
    src/cli/CliRunner.cpp
    include/pinnote/cli/CliRunner.h
)
target_link_libraries(pn PRIVATE pinnote_core)
target_compile_options(pn PRIVATE -Wall -Wextra)
target_compile_definitions(pn PRIVATE PINNOTE_VERSION="${PROJECT_VERSION}")

add_executable(pn-new
    src/cli/main_new.cpp
    src/cli/CliRunner.cpp
    include/pinnote/cli/CliRunner.h
)
target_link_libraries(pn-new PRIVATE pinnote_core)
target_compile_options(pn-new PRIVATE -Wall -Wextra)
target_compile_definitions(pn-new PRIVATE PINNOTE_VERSION="${PROJECT_VERSION}")

add_executable(pn-help
    src/cli/main_help.cpp
    src/cli/CliRunner.cpp
    include/pinnote/cli/CliRunner.h
)
target_link_libraries(pn-help PRIVATE pinnote_core)
target_compile_options(pn-help PRIVATE -Wall -Wextra)
target_compile_definitions(pn-help PRIVATE PINNOTE_VERSION="${PROJECT_VERSION}")

# ---------------------------------------------------------------------------
# Install rules with explicit permissions (never inherited from the checkout)
# ---------------------------------------------------------------------------
# Every directory the install step creates is 755, whatever the umask is.
set(CMAKE_INSTALL_DEFAULT_DIRECTORY_PERMISSIONS
    OWNER_READ OWNER_WRITE OWNER_EXECUTE
    GROUP_READ GROUP_EXECUTE
    WORLD_READ WORLD_EXECUTE)

install(TARGETS pinnote pn pn-new pn-help
    RUNTIME DESTINATION bin
    PERMISSIONS
        OWNER_READ OWNER_WRITE OWNER_EXECUTE
        GROUP_READ GROUP_EXECUTE
        WORLD_READ WORLD_EXECUTE)

install(FILES packaging/pinnote.desktop
    DESTINATION share/applications
    PERMISSIONS OWNER_READ OWNER_WRITE GROUP_READ WORLD_READ)
install(FILES resources/icons/pinnote.svg
    DESTINATION share/icons/hicolor/scalable/apps
    PERMISSIONS OWNER_READ OWNER_WRITE GROUP_READ WORLD_READ)
foreach(icon_size IN ITEMS 16 24 32 48 64 128 256)
    install(FILES resources/icons/png/pinnote-${icon_size}.png
        DESTINATION share/icons/hicolor/${icon_size}x${icon_size}/apps
        RENAME pinnote.png
        PERMISSIONS OWNER_READ OWNER_WRITE GROUP_READ WORLD_READ)
endforeach()
install(FILES README.md CHANGELOG.md LICENSE
    DESTINATION share/doc/pinnote
    PERMISSIONS OWNER_READ OWNER_WRITE GROUP_READ WORLD_READ)

# The checkout may live on a drive that reports 777 for every file. Normalize
# the modes of the files and directories PinNote installs, addressed by their
# exact paths. The install prefix itself and every unrelated system path stay
# untouched.
install(CODE [[
    set(pinnote_dir_access
        OWNER_READ OWNER_WRITE OWNER_EXECUTE
        GROUP_READ GROUP_EXECUTE
        WORLD_READ WORLD_EXECUTE)
    set(pinnote_file_access OWNER_READ OWNER_WRITE GROUP_READ WORLD_READ)
    set(pinnote_root "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}")

    set(pinnote_directories
        "${pinnote_root}/bin"
        "${pinnote_root}/share/applications"
        "${pinnote_root}/share/doc/pinnote"
        "${pinnote_root}/share/icons/hicolor/scalable/apps")
    set(pinnote_binaries
        "${pinnote_root}/bin/pinnote"
        "${pinnote_root}/bin/pn"
        "${pinnote_root}/bin/pn-new"
        "${pinnote_root}/bin/pn-help")
    set(pinnote_documents
        "${pinnote_root}/share/applications/pinnote.desktop"
        "${pinnote_root}/share/doc/pinnote/README.md"
        "${pinnote_root}/share/doc/pinnote/CHANGELOG.md"
        "${pinnote_root}/share/doc/pinnote/LICENSE"
        "${pinnote_root}/share/icons/hicolor/scalable/apps/pinnote.svg")

    foreach(pinnote_icon_size IN ITEMS 16 24 32 48 64 128 256)
        list(APPEND pinnote_directories
            "${pinnote_root}/share/icons/hicolor/${pinnote_icon_size}x${pinnote_icon_size}/apps")
        list(APPEND pinnote_documents
            "${pinnote_root}/share/icons/hicolor/${pinnote_icon_size}x${pinnote_icon_size}/apps/pinnote.png")
    endforeach()

    foreach(pinnote_directory IN LISTS pinnote_directories)
        if(IS_DIRECTORY "${pinnote_directory}")
            file(CHMOD "${pinnote_directory}" PERMISSIONS ${pinnote_dir_access})
        endif()
    endforeach()
    foreach(pinnote_binary IN LISTS pinnote_binaries)
        if(EXISTS "${pinnote_binary}")
            file(CHMOD "${pinnote_binary}" PERMISSIONS ${pinnote_dir_access})
        endif()
    endforeach()
    foreach(pinnote_document IN LISTS pinnote_documents)
        if(EXISTS "${pinnote_document}")
            file(CHMOD "${pinnote_document}" PERMISSIONS ${pinnote_file_access})
        endif()
    endforeach()
]])

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------
enable_testing()

add_executable(tst_note_repository tests/test_note_repository.cpp)
target_link_libraries(tst_note_repository PRIVATE pinnote_core Qt6::Test)
add_test(NAME note_repository COMMAND tst_note_repository)
set_tests_properties(note_repository PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(tst_note_service tests/test_note_service.cpp)
target_link_libraries(tst_note_service PRIVATE pinnote_core Qt6::Test)
add_test(NAME note_service COMMAND tst_note_service)
set_tests_properties(note_service PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(tst_tags tests/test_tags.cpp)
target_link_libraries(tst_tags PRIVATE pinnote_core Qt6::Gui Qt6::Test)
add_test(NAME tags COMMAND tst_tags)

add_executable(tst_cli tests/test_cli.cpp)
target_link_libraries(tst_cli PRIVATE pinnote_core Qt6::Test)
target_compile_definitions(tst_cli PRIVATE
    PN_BIN="$<TARGET_FILE:pn>"
    PN_NEW_BIN="$<TARGET_FILE:pn-new>"
    PN_HELP_BIN="$<TARGET_FILE:pn-help>"
)
add_dependencies(tst_cli pn pn-new pn-help)
add_test(NAME cli COMMAND tst_cli)
set_tests_properties(cli PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(tst_note_window tests/test_note_window.cpp
    src/ui/NoteWindow.cpp
    src/ui/ThemeManager.cpp
    include/pinnote/ui/NoteWindow.h
    include/pinnote/ui/ThemeManager.h
)
target_link_libraries(tst_note_window PRIVATE pinnote_core Qt6::Widgets Qt6::Test)
qt_add_resources(tst_note_window "pinnote_test_assets"
    PREFIX "/"
    BASE "resources"
    FILES resources/styles/app.qss
)
add_test(NAME note_window COMMAND tst_note_window)
set_tests_properties(note_window PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(tst_gui_sync tests/test_gui_sync.cpp
    src/ui/HubWindow.cpp
    src/ui/NoteWindow.cpp
    src/ui/SettingsDialog.cpp
    src/ui/ThemeManager.cpp
    include/pinnote/ui/HubWindow.h
    include/pinnote/ui/NoteWindow.h
    include/pinnote/ui/SettingsDialog.h
    include/pinnote/ui/ThemeManager.h
)
target_link_libraries(tst_gui_sync PRIVATE pinnote_core Qt6::Widgets Qt6::Test)
target_compile_definitions(tst_gui_sync PRIVATE
    PN_BIN="$<TARGET_FILE:pn>"
    PN_NEW_BIN="$<TARGET_FILE:pn-new>"
)
qt_add_resources(tst_gui_sync "pinnote_sync_assets"
    PREFIX "/"
    BASE "resources"
    FILES
        resources/styles/app.qss
        resources/icons/png/pinnote-16.png
        resources/icons/png/pinnote-24.png
        resources/icons/png/pinnote-32.png
        resources/icons/png/pinnote-48.png
        resources/icons/png/pinnote-64.png
        resources/icons/png/pinnote-128.png
        resources/icons/png/pinnote-256.png
)
add_dependencies(tst_gui_sync pn pn-new)
add_test(NAME gui_sync COMMAND tst_gui_sync)
set_tests_properties(gui_sync PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(tst_sync tests/test_sync.cpp)
target_link_libraries(tst_sync PRIVATE pinnote_core Qt6::Test Qt6::Network)
add_test(NAME sync COMMAND tst_sync)
set_tests_properties(sync PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(tst_settings tests/test_settings.cpp
    src/ui/SettingsDialog.cpp
    src/ui/ThemeManager.cpp
    include/pinnote/ui/SettingsDialog.h
    include/pinnote/ui/ThemeManager.h
)
target_link_libraries(tst_settings PRIVATE pinnote_core Qt6::Widgets Qt6::Test)
qt_add_resources(tst_settings "pinnote_settings_assets"
    PREFIX "/"
    BASE "resources"
    FILES resources/styles/app.qss
)
add_test(NAME settings COMMAND tst_settings)
set_tests_properties(settings PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(tst_context_menu tests/test_context_menu.cpp
    src/ui/HubWindow.cpp
    src/ui/NoteWindow.cpp
    src/ui/SettingsDialog.cpp
    src/ui/ThemeManager.cpp
    include/pinnote/ui/HubWindow.h
    include/pinnote/ui/NoteWindow.h
    include/pinnote/ui/SettingsDialog.h
    include/pinnote/ui/ThemeManager.h
)
target_link_libraries(tst_context_menu PRIVATE pinnote_core Qt6::Widgets Qt6::Test)
qt_add_resources(tst_context_menu "pinnote_menu_assets"
    PREFIX "/"
    BASE "resources"
    FILES
        resources/styles/app.qss
        resources/icons/png/pinnote-16.png
        resources/icons/png/pinnote-24.png
        resources/icons/png/pinnote-32.png
        resources/icons/png/pinnote-48.png
        resources/icons/png/pinnote-64.png
        resources/icons/png/pinnote-128.png
        resources/icons/png/pinnote-256.png
)
add_test(NAME context_menu COMMAND tst_context_menu)
set_tests_properties(context_menu PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

# ---------------------------------------------------------------------------
# Debian packaging (CPack)
# ---------------------------------------------------------------------------
set(CPACK_GENERATOR "DEB")
set(CPACK_PACKAGE_NAME "pinnote")
set(CPACK_PACKAGE_VENDOR "Abdughafur Khujzoda")
set(CPACK_PACKAGE_CONTACT "Abdughafur Khujzoda <abdughafur@users.noreply.github.com>")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Lightweight sticky notes for the Linux desktop")
set(CPACK_PACKAGE_DESCRIPTION
"PinNote keeps quick notes on your desktop. Each note is an independent window.
Notes save automatically to a local SQLite database and come back after a restart.
A small command line tool (pn, pn-new, pn-help) shares the same database.")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_FILE_NAME "pinnote_${PROJECT_VERSION}_amd64")
set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")
set(CPACK_DEBIAN_PACKAGE_NAME "pinnote")
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "Abdughafur Khujzoda <abdughafur@users.noreply.github.com>")
set(CPACK_DEBIAN_PACKAGE_SECTION "utils")
set(CPACK_DEBIAN_PACKAGE_PRIORITY "optional")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
# The SQLite driver is a separate plugin, so the shared library scan misses it.
set(CPACK_DEBIAN_PACKAGE_DEPENDS "libqt6sql6-sqlite")
set(CPACK_DEBIAN_PACKAGE_CONTROL_EXTRA
    "${CMAKE_CURRENT_SOURCE_DIR}/packaging/debian/postinst;${CMAKE_CURRENT_SOURCE_DIR}/packaging/debian/postrm")
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")
include(CPack)
