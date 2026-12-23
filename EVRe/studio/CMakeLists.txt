# SPDX-License-Identifier: Apache-2.0
# EVRe Studio: a register tool for EVRe devices (Qt 6, C++17).
#
#   EVReStudio       the program
#   evre_gui_test    the real window driven by QtTest against tests/fake_device.py
#   evre_map_test    the map files: load, save (only what changed), overlays, checks
#   evre             the command-line tool: validate, export, info, read, dump, watch, write
#   evre-sim         a device made from a map, over TCP
#   evre_probe       the protocol core without the window, for checking a device (reads only;
#                    the one write is the login token when EVRE_TOKEN is set)
#   evre_fake_fast   a fake EVRe device fast enough to measure the Studio
#   evre_fast_test   Fast EVRe without a window: the block's rules, the clock's fit, the source
#   evre_listen_test Listen without a window or a USB device: the two capture decoders on replayed captures
#   EVReStudioPhone  the phone's interface in Qt Quick (src/phone), with EVRE_PHONE (always on Android)
#   evre_phone_test  the phone's window driven by QtTest, with EVRE_PHONE
#
# On Android only EVReStudioPhone is built, as an APK (the target apk; android/ holds its manifest and the Java USB
# layer).
cmake_minimum_required(VERSION 3.21)
project(EVReStudio VERSION 1.6.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets Network SerialPort Test LinguistTools)
# The phone's interface (Qt Quick, STUDIO.md 25.6): off on a desktop unless asked for, always on Android, where it is
# the only program
option(EVRE_PHONE "Build the phone program EVReStudioPhone (Qt Quick) and its test" OFF)
if(ANDROID)
    set(EVRE_PHONE ON)
endif()
if(EVRE_PHONE)
    find_package(Qt6 REQUIRED COMPONENTS Quick QuickControls2)
endif()

# Warnings on for all our code (GCC and Clang; MSVC keeps its defaults).
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Wall -Wextra)
endif()

# The EVRe protocol and the map file, without any window: the Studio, the
# probe and the fast fake device are all built on it, and compile it once.
qt_add_library(evre_protocol STATIC
    src/evre/frame.h            src/evre/frame.cpp
    src/evre/link.h             src/evre/link.cpp
    src/evre/usb_bridge.h
    src/evre/link_android.h     src/evre/link_android.cpp
    src/evre/master.h           src/evre/master.cpp
    src/evre/registers.h
    src/model/device_map.h      src/model/device_map.cpp
    src/model/map_file.cpp      src/model/map_check.cpp
    src/model/json_doc.h        src/model/json_doc.cpp
    src/model/map_export.h      src/model/map_export.cpp
    src/model/bus_file.h        src/model/bus_file.cpp
    src/io/fast_stream.h        src/io/fast_stream.cpp
    src/io/usb_capture.h        src/io/usb_capture.cpp
    src/io/listen_link.h        src/io/listen_link.cpp
    src/io/usbpcap_capture.h    src/io/usbpcap_capture.cpp
    src/model/fast_recording.h  src/model/fast_recording.cpp
    src/model/fast_store.h      src/model/fast_store.cpp
)
target_include_directories(evre_protocol PUBLIC src)
target_link_libraries(evre_protocol PUBLIC Qt6::Core Qt6::Network Qt6::SerialPort)
# Android's USB host API is Java's: the bridge between it and AndroidUsbLink (android/src/.../EvreUsb.java)
if(ANDROID)
    target_sources(evre_protocol PRIVATE src/evre/usb_bridge_jni.cpp)
endif()
# Listen's live capture on Linux: /dev/usbmonN and its ioctls exist nowhere else
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_sources(evre_protocol PRIVATE src/io/usbmon_capture.h src/io/usbmon_capture.cpp)
endif()
# On Windows the capture is another program, built everywhere so its handling is tested everywhere; what finds a COM
# port's USB device is SetupAPI and the hubs' ioctls
if(WIN32)
    target_sources(evre_protocol PRIVATE src/io/usbpcap_lookup.cpp)
    target_link_libraries(evre_protocol PRIVATE setupapi cfgmgr32)
endif()

# The engine, the API and the models without Qt Widgets (Qt Gui only: QColor, QFont, QUndoStack): both interfaces,
# the desktop's and the phone's, are built on it. The theme's colours and the language are here too, and the
# translations' .qm with them, so each program has it at :/i18n.
qt_add_library(evre_engine STATIC
    src/model/expr.h            src/model/expr.cpp
    src/model/math_lines.h      src/model/math_lines.cpp
    src/model/recording_file.h  src/model/recording_file.cpp
    src/model/analysis.h        src/model/analysis.cpp
    src/model/register_model.h  src/model/register_model.cpp
    src/model/map_document.h    src/model/map_document.cpp
    src/io/reg_table.h
    src/io/engine.h             src/io/engine.cpp
    src/api/api_server.h        src/api/api_server.cpp
    src/ui/value_pace.h         src/ui/value_pace.cpp
    src/ui/chart_data.h         src/ui/chart_data.cpp
    src/ui/theme.h              src/ui/theme_colors.cpp
    src/ui/language.h           src/ui/language.cpp
    src/ui/help_topics.h        src/ui/help_topics.cpp
)
target_include_directories(evre_engine PUBLIC src)
target_compile_definitions(evre_engine PUBLIC EVRE_STUDIO_VERSION="${PROJECT_VERSION}")
target_link_libraries(evre_engine PUBLIC evre_protocol Qt6::Gui)
if(WIN32)
    target_link_libraries(evre_engine PRIVATE winmm) # timeBeginPeriod: 1 ms timers for the poll loop
endif()
# The translations: every text of src/ through tr() and qsTr() (English is the source), the .qm built into the engine
# at :/i18n (language.h), so into both programs. `cmake --build . --target update_translations` brings the .ts files
# up to the sources (translations/README.md); the phone's .qml files are read too, also when EVRE_PHONE is off.
file(GLOB_RECURSE STUDIO_TEXT_SOURCES CONFIGURE_DEPENDS src/*.cpp src/*.h src/*.qml)
qt_add_translations(evre_engine
    TS_FILES translations/evre_studio_ar.ts
    SOURCES ${STUDIO_TEXT_SOURCES}
    LUPDATE_OPTIONS -no-obsolete -locations none
    RESOURCE_PREFIX /i18n)

# The desktop's programs: on Android each qt_add_executable would be an APK of its own, and the phone has an interface
# of its own (EVReStudioPhone, at the end)
if(NOT ANDROID)

# The rest of the Studio without main(): the program and the GUI test are both
# built on it, so a new source file is one more line here (or in
# evre_engine or evre_protocol above) and nowhere else.
qt_add_library(evre_studio_core STATIC
    src/ui/bulk_write_dialog.h  src/ui/bulk_write_dialog.cpp
    src/ui/bus_panel.h          src/ui/bus_panel.cpp
    src/ui/bus_device_dialog.h  src/ui/bus_device_dialog.cpp
    src/ui/bus_preset_dialog.h  src/ui/bus_preset_dialog.cpp
    src/ui/theme.h              src/ui/theme.cpp
    src/ui/ui_helpers.h         src/ui/ui_helpers.cpp
    src/ui/limit_spin_box.h     src/ui/limit_spin_box.cpp
    src/ui/elided_label.h       src/ui/elided_label.cpp
    src/ui/elided_combo.h
    src/ui/touch_scroll.h       src/ui/touch_scroll.cpp
    src/ui/value_delegate.h     src/ui/value_delegate.cpp
    src/ui/event_log.h          src/ui/event_log.cpp
    src/ui/bit_view.h           src/ui/bit_view.cpp
    src/ui/dump_tab.h           src/ui/dump_tab.cpp
    src/ui/dump_view.h          src/ui/dump_view.cpp
    src/ui/quick_write_panel.h  src/ui/quick_write_panel.cpp
    src/ui/chart_widget.h       src/ui/chart_widget.cpp
    src/ui/gpu_lines.h          src/ui/gpu_lines.cpp
    src/ui/math_line_dialog.h   src/ui/math_line_dialog.cpp
    src/ui/formula_completer.h  src/ui/formula_completer.cpp
    src/ui/chart_tab.h          src/ui/chart_tab.cpp
    src/ui/recording_window.h   src/ui/recording_window.cpp
    src/ui/analysis_window.h    src/ui/analysis_window.cpp
    src/ui/monitor_tab.h        src/ui/monitor_tab.cpp
    src/ui/map_table_model.h    src/ui/map_table_model.cpp
    src/ui/name_table.h         src/ui/name_table.cpp
    src/ui/field_editor.h       src/ui/field_editor.cpp
    src/ui/register_editor.h    src/ui/register_editor.cpp
    src/ui/map_settings_dialog.h src/ui/map_settings_dialog.cpp
    src/ui/map_editor_tab.h     src/ui/map_editor_tab.cpp
    src/ui/registers_tab.h      src/ui/registers_tab.cpp
    src/ui/sidebar.h            src/ui/sidebar.cpp
    src/ui/sidebar_dock.h       src/ui/sidebar_dock.cpp
    src/ui/fold_button.h        src/ui/fold_button.cpp
    src/ui/help_dialog.h        src/ui/help_dialog.cpp
    src/ui/frame_clock.h        src/ui/frame_clock.cpp
    src/ui/main_window.h        src/ui/main_window.cpp
    src/ui/main_window_bus.cpp
)
target_include_directories(evre_studio_core PUBLIC src)
# The Studio's icon, the teknile mark (packaging/icons, made from its SVG): every window's, from the core's resources
# at :/icons; the programs' on Windows (packaging/windows/evre_studio.rc.in)
qt_add_resources(evre_studio_core studio_icons PREFIX /icons BASE packaging/icons FILES
    packaging/icons/evre-studio-16.png packaging/icons/evre-studio-24.png packaging/icons/evre-studio-32.png
    packaging/icons/evre-studio-48.png packaging/icons/evre-studio-64.png packaging/icons/evre-studio-128.png
    packaging/icons/evre-studio-256.png)
target_link_libraries(evre_studio_core PUBLIC evre_engine Qt6::Widgets)
if(WIN32)
    # timeBeginPeriod: 1 ms timers; DwmFlush: frames at the display refresh; Direct3D 11 and DirectComposition:
    # the chart's plot on a GPU, a layer of the window
    target_link_libraries(evre_studio_core PRIVATE winmm dwmapi d3d11 dxgi d3dcompiler dcomp)
endif()

# On Windows each shipped program carries the icon and a version block (packaging/windows/evre_studio.rc.in): the
# product, its version and the program's own description, which code signing asks of every signed file
if(WIN32)
    enable_language(RC)
    set(EVRE_ICON_FILE "${CMAKE_CURRENT_SOURCE_DIR}/packaging/icons/evre-studio.ico")
endif()
function(evre_version_info target description)
    if(WIN32)
        set(EVRE_RC_NAME "${target}")
        set(EVRE_RC_DESCRIPTION "${description}")
        configure_file(packaging/windows/evre_studio.rc.in ${CMAKE_CURRENT_BINARY_DIR}/${target}.rc @ONLY)
        target_sources(${target} PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/${target}.rc)
    endif()
endfunction()

qt_add_executable(EVReStudio WIN32 src/main.cpp)
target_link_libraries(EVReStudio PRIVATE evre_studio_core)
evre_version_info(EVReStudio "EVRe Studio")

# The maps travel with the programs: maps/ is copied beside them at every
# build, so an edited map is there even when no program had to be linked
# again. Every program that opens maps/ beside itself depends on it.
add_custom_target(evre_maps ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/maps $<TARGET_FILE_DIR:EVReStudio>/maps)
add_dependencies(EVReStudio evre_maps)

# The real window driven by QtTest against tests/fake_device.py (it writes: the
# fake device only). It opens the maps copied beside it.
qt_add_executable(evre_gui_test tests/gui_test.cpp)
target_link_libraries(evre_gui_test PRIVATE evre_studio_core Qt6::Test)
# the translations' own checks read the .ts files where they are kept
target_compile_definitions(evre_gui_test PRIVATE EVRE_TRANSLATIONS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/translations")
add_dependencies(evre_gui_test evre_maps evre_captures)
if(EVRE_SWEEP) # LOCAL ONLY
    qt_add_executable(evre_desk_sweep ${EVRE_SWEEP}/desk_sweep.cpp)
    target_link_libraries(evre_desk_sweep PRIVATE evre_studio_core Qt6::Test)
    target_compile_options(evre_desk_sweep PRIVATE -O0 -g0 -w)
    if(EXISTS ${EVRE_SWEEP}/probe.cpp)
        qt_add_executable(evre_probe_ui ${EVRE_SWEEP}/probe.cpp)
        target_link_libraries(evre_probe_ui PRIVATE evre_studio_core Qt6::Test)
    endif()
endif()

# evre: the EVRe tools on the command line (validate, export, info, read, dump,
# watch, write), on the protocol core without a window.
qt_add_executable(evre cli/evre.cpp)
target_link_libraries(evre PRIVATE evre_protocol)
evre_version_info(evre "EVRe command-line tools")

# evre-sim: an EVRe device made from a map, over TCP (defaults, write-only,
# action, write-1-to-clear, login, persist: as the map says).
qt_add_executable(evre-sim cli/evre_sim.cpp)
target_link_libraries(evre-sim PRIVATE evre_protocol)
evre_version_info(evre-sim "EVRe device simulator")

# The map files without a window or a device: every map in maps/ (and the
# files named on its command line) must save back byte for byte.
qt_add_executable(evre_map_test tests/map_test.cpp)
target_link_libraries(evre_map_test PRIVATE evre_protocol Qt6::Test)
add_dependencies(evre_map_test evre_maps)

# Fast EVRe without a window or a device: the block's rules, a fuzz, the clock's fit, the fake devices' source,
# and the frames lib/fast builds (tests/fast_lib_test.py).
qt_add_executable(evre_fast_test tests/fast_test.cpp)
target_link_libraries(evre_fast_test PRIVATE evre_protocol Qt6::Test)

# Listen's capture decoders without a window, a driver or a USB device: the captures tests/make_captures.py wrote travel
# with the test as the maps do.
add_custom_target(evre_captures ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/tests/captures $<TARGET_FILE_DIR:EVReStudio>/captures)
qt_add_executable(evre_listen_test tests/listen_test.cpp)
target_link_libraries(evre_listen_test PRIVATE evre_protocol Qt6::Test)
add_dependencies(evre_listen_test evre_maps evre_captures)

# The protocol core without the window, for checking it against a real device (reads only;
# the one write is the login token when EVRE_TOKEN is set).
qt_add_executable(evre_probe tests/evre_probe.cpp)
target_link_libraries(evre_probe PRIVATE evre_protocol)

# A fake EVRe device fast enough to measure the Studio at thousands of polls a
# second. Without a map argument it opens the example map copied beside it.
qt_add_executable(evre_fake_fast tests/fake_device_fast.cpp)
target_link_libraries(evre_fake_fast PRIVATE evre_protocol)
add_dependencies(evre_fake_fast evre_maps)

endif() # NOT ANDROID

# The phone's interface in Qt Quick (src/phone, STUDIO.md 25.6): the screens (src/phone/qml) and their C++ classes are
# the QML module EVRe.Phone, a static library that the program and its test both link (its plugin imported by
# Q_IMPORT_QML_PLUGIN); the program sets the Material style and loads Main.qml (phone_app.cpp)
if(EVRE_PHONE)
    # the screens at the module's root (qrc:/qt/qml/EVRe/Phone/Main.qml), where they find each other by name
    foreach(screen Main DrawerPage ConnectDrawer SettingsDrawer LinkPill RecordButton LogScreen MonitorScreen PhoneIcon HelpScreen PlaceholderScreen P9Screen RegistersScreen RegisterRow PinTile
            RegisterSheet SlimScrollBar EmptyState ChartScreen LaneHeader MeasureStrip PhoneMenu FilterChip FrameSheet)
        set_source_files_properties(src/phone/qml/${screen}.qml PROPERTIES QT_RESOURCE_ALIAS ${screen}.qml)
    endforeach()
    qt_add_library(evre_phone_qml STATIC)
    qt_add_qml_module(evre_phone_qml
        URI EVRe.Phone
        VERSION 1.0
        RESOURCE_PREFIX /qt/qml
        OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/qml/EVRe/Phone
        PLUGIN_TARGET evre_phone_qmlplugin
        CLASS_NAME EVRePhonePlugin
        QML_FILES
            src/phone/qml/Main.qml
            src/phone/qml/DrawerPage.qml
            src/phone/qml/ConnectDrawer.qml
            src/phone/qml/SettingsDrawer.qml
            src/phone/qml/LinkPill.qml
            src/phone/qml/RecordButton.qml
            src/phone/qml/LogScreen.qml
            src/phone/qml/PhoneIcon.qml
            src/phone/qml/HelpScreen.qml
            src/phone/qml/PlaceholderScreen.qml
            src/phone/qml/P9Screen.qml
            src/phone/qml/RegistersScreen.qml
            src/phone/qml/RegisterRow.qml
            src/phone/qml/PinTile.qml
            src/phone/qml/RegisterSheet.qml
            src/phone/qml/SlimScrollBar.qml
            src/phone/qml/EmptyState.qml
            src/phone/qml/ChartScreen.qml
            src/phone/qml/LaneHeader.qml
            src/phone/qml/MeasureStrip.qml
            src/phone/qml/MonitorScreen.qml
            src/phone/qml/PhoneMenu.qml
            src/phone/qml/FilterChip.qml
            src/phone/qml/FrameSheet.qml
            src/phone/qml/PressTint.qml
        SOURCES
            src/phone/phone_theme.h     src/phone/phone_theme.cpp
            src/phone/phone_language.h  src/phone/phone_language.cpp
            src/phone/phone_app.h       src/phone/phone_app.cpp
            src/phone/phone_session.h   src/phone/phone_session.cpp
            src/phone/port_list.h       src/phone/port_list.cpp
            src/phone/log_model.h       src/phone/log_model.cpp
            src/phone/register_list.h   src/phone/register_list.cpp
            src/phone/trend_line.h      src/phone/trend_line.cpp
            src/phone/pin_list.h        src/phone/pin_list.cpp
            src/phone/p9_proof.h        src/phone/p9_proof.cpp
            src/phone/phone_system.h    src/phone/phone_system.cpp
            src/phone/phone_help.h      src/phone/phone_help.cpp
            src/phone/chart_item.h      src/phone/chart_item.cpp
            src/phone/chart_demo.h      src/phone/chart_demo.cpp
            src/phone/frame_log.h       src/phone/frame_log.cpp
            src/phone/row_filter.h      src/phone/row_filter.cpp)
    # src/phone too: the generated type registrations include the classes' headers by their bare names
    target_include_directories(evre_phone_qml PUBLIC src PRIVATE src/phone)
    target_link_libraries(evre_phone_qml PUBLIC evre_engine Qt6::Quick Qt6::QuickControls2)

    qt_add_executable(EVReStudioPhone WIN32 src/phone/main_phone.cpp)
    target_link_libraries(EVReStudioPhone PRIVATE evre_phone_qml evre_phone_qmlplugin)
    if(ANDROID)
        target_link_libraries(EVReStudioPhone PRIVATE log) # P-9's lines go to logcat under a tag of their own
        # The APK (the target EVReStudioPhone_make_apk, or apk), package com.teknile.evrestudio: the manifest and the
        # Java USB layer from android/, arm64-v8a, Android 9 (API 28) and newer, the version code from the version
        # (1.5.0 -> 10500)
        math(EXPR EVRE_ANDROID_VERSION_CODE
            "${PROJECT_VERSION_MAJOR} * 10000 + ${PROJECT_VERSION_MINOR} * 100 + ${PROJECT_VERSION_PATCH}")
        set_target_properties(EVReStudioPhone PROPERTIES
            QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android"
            QT_ANDROID_MIN_SDK_VERSION 28
            QT_ANDROID_TARGET_SDK_VERSION 34
            QT_ANDROID_VERSION_CODE ${EVRE_ANDROID_VERSION_CODE}
            QT_ANDROID_VERSION_NAME "${PROJECT_VERSION}")
        # the maps go into the APK's assets (assets:/maps, phone_app.cpp mapsFolder), copied into the package's build
        # folder before androiddeployqt makes the APK
        add_custom_target(evre_android_maps ALL
            COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/maps
                ${CMAKE_CURRENT_BINARY_DIR}/android-build/assets/maps)
        add_dependencies(EVReStudioPhone evre_android_maps)
    else()
        # on a desktop for checks and trying (a 412 x 915 window), with maps/ beside it
        add_dependencies(EVReStudioPhone evre_maps)
        evre_version_info(EVReStudioPhone "EVRe Studio for phones")
        # the phone's window driven by QtTest (tests/phone_test.cpp, STUDIO.md 26.11)
        qt_add_executable(evre_phone_test tests/phone_test.cpp)
        target_link_libraries(evre_phone_test PRIVATE evre_phone_qml evre_phone_qmlplugin Qt6::Test)
        # Android's own start in the theme's colours: the test compares android/res with them
        target_compile_definitions(evre_phone_test PRIVATE EVRE_ANDROID_DIR="${CMAKE_CURRENT_SOURCE_DIR}/android")
        add_dependencies(evre_phone_test evre_maps evre_fake_fast) # the fast lines' check starts evre_fake_fast
        if(EVRE_SWEEP) # LOCAL ONLY
            qt_add_executable(evre_phone_sweep ${EVRE_SWEEP}/phone_sweep.cpp)
            target_include_directories(evre_phone_sweep PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
            target_link_libraries(evre_phone_sweep PRIVATE evre_phone_qml evre_phone_qmlplugin Qt6::Test)
            target_compile_definitions(evre_phone_sweep PRIVATE EVRE_ANDROID_DIR="${CMAKE_CURRENT_SOURCE_DIR}/android")
            target_compile_options(evre_phone_sweep PRIVATE -O0 -g0 -w)
        endif()
        # a crash names its check and prints its stack with the functions' names (Linux)
        if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
            target_link_options(evre_phone_test PRIVATE -rdynamic)
        endif()
    endif()
endif()
