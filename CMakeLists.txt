cmake_minimum_required(VERSION 3.21)
project(uos_measure VERSION 0.1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_AUTOMOC ON)
find_package(Qt6 REQUIRED COMPONENTS Quick QuickControls2 DBus Widgets Network)
find_package(X11 REQUIRED COMPONENTS Xcursor)
find_package(Dtk6 REQUIRED COMPONENTS Core Gui Declarative Widget)
add_library(inspection-toolbar STATIC src/InspectionToolbar.cpp src/InspectionToolbar.h
    third_party/deepin-screen-recorder/src/widgets/toolbar.cpp
    third_party/deepin-screen-recorder/src/widgets/toolbar.h
    third_party/deepin-screen-recorder/src/widgets/savebutton.cpp
    third_party/deepin-screen-recorder/src/widgets/savebutton.h
    third_party/deepin-screen-recorder/src/widgets/savemenumanager.cpp
    third_party/deepin-screen-recorder/src/widgets/savemenumanager.h
    third_party/deepin-screen-recorder/src/widgets/tooltips.cpp
    third_party/deepin-screen-recorder/src/widgets/tooltips.h
    third_party/deepin-screen-recorder/src/widgets/toolbutton.cpp
    third_party/deepin-screen-recorder/src/widgets/toolbutton.h
    third_party/deepin-screen-recorder/src/widgets/colortoolwidget.cpp
    third_party/deepin-screen-recorder/src/widgets/colortoolwidget.h)
target_link_libraries(inspection-toolbar PUBLIC Qt6::Quick Qt6::Widgets Dtk6::Gui Dtk6::Widget X11::X11)
qt_add_resources(inspection-toolbar measurement_icons PREFIX / FILES
    assets/icons/unit-arrow-down.svg
    assets/icons/save-dropdown.svg assets/icons/save-dropdown-dark.svg
    third_party/deepin-screen-recorder/assets/image/other/node.svg
    assets/icons/measurement.svg assets/icons/measurement-dark.svg
    assets/icons/color.svg assets/icons/color-dark.svg
    assets/icons/text.svg assets/icons/text-dark.svg
    assets/icons/quick-copy.svg assets/icons/quick-copy-dark.svg
    assets/icons/quick-annotate.svg assets/icons/quick-annotate-dark.svg
    assets/icons/quick-settings.svg assets/icons/quick-settings-dark.svg
    assets/icons/quick-finish.svg assets/icons/quick-finish-dark.svg
    assets/icons/annotate-move.svg assets/icons/annotate-move-dark.svg
    assets/icons/annotate-quick.svg assets/icons/annotate-quick-dark.svg
    assets/icons/annotate-arrow.svg assets/icons/annotate-arrow-dark.svg
    assets/icons/annotate-undo.svg assets/icons/annotate-undo-dark.svg
    assets/icons/annotate-redo.svg assets/icons/annotate-redo-dark.svg
    assets/icons/annotate-delete.svg assets/icons/annotate-delete-dark.svg
    assets/icons/annotate-save.svg assets/icons/annotate-save-dark.svg
    assets/icons/annotate-copy.svg assets/icons/annotate-copy-dark.svg)
file(GLOB toolbar_icons CONFIGURE_DEPENDS "third_party/deepin-screen-recorder/assets/icons/texts/*.svg")
qt_add_resources(inspection-toolbar toolbar_icons PREFIX /icons/deepin/builtin/texts BASE third_party/deepin-screen-recorder/assets/icons/texts FILES ${toolbar_icons})
file(GLOB toolbar_colors CONFIGURE_DEPENDS "third_party/deepin-screen-recorder/assets/image/color_pen/*.svg")
qt_add_resources(inspection-toolbar toolbar_colors PREFIX /color_pen BASE third_party/deepin-screen-recorder/assets/image/color_pen FILES ${toolbar_colors})
qt_add_executable(uos-measure src/NativeCheckBox.h src/main.cpp src/AnnotationSession.h src/Capture.h src/DesktopShortcut.h src/DesktopShortcut.cpp src/AppService.h src/AppService.cpp)
target_compile_definitions(uos-measure PRIVATE UOS_MEASURE_VERSION="${PROJECT_VERSION}")
qt_add_resources(uos-measure ui PREFIX / FILES docs/help.html qml/Main.qml assets/logo.svg assets/logo.png
    third_party/dde-control-center/DccColorDialog.qml
    third_party/dde-control-center/DccSaturationLightnessPicker.qml)
qt_add_resources(uos-measure picker_icons PREFIX /dsg/icons BASE third_party/dde-control-center/icons FILES third_party/dde-control-center/icons/color_extractor.dci)
target_link_libraries(uos-measure PRIVATE inspection-toolbar Qt6::Quick Qt6::QuickControls2 Qt6::DBus Qt6::Widgets Qt6::Network X11::X11 X11::Xcursor Dtk6::Core Dtk6::Gui Dtk6::Declarative Dtk6::Widget)
install(TARGETS uos-measure RUNTIME DESTINATION bin)
install(FILES assets/logo.png DESTINATION share/icons/hicolor/256x256/apps RENAME uos-measure-unified.png)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(measure-backend-tests tests/BackendTests.cpp src/Capture.h src/DesktopShortcut.cpp src/DesktopShortcut.h src/AppService.h src/AppService.cpp)
    target_include_directories(measure-backend-tests PRIVATE src)
    target_link_libraries(measure-backend-tests PRIVATE Qt6::Quick Qt6::Widgets Qt6::Test Qt6::DBus Dtk6::Core X11::X11 X11::Xcursor Dtk6::Gui Dtk6::Widget)
    qt_add_executable(measure-interaction-tests src/NativeCheckBox.h tests/InteractionTests.cpp src/AnnotationSession.h src/Capture.h)
    target_compile_definitions(measure-interaction-tests PRIVATE TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(measure-interaction-tests PRIVATE inspection-toolbar)
    target_link_libraries(measure-interaction-tests PRIVATE Qt6::Quick Qt6::Widgets Qt6::Test Dtk6::Gui)
    qt_add_resources(measure-interaction-tests test_assets PREFIX / FILES assets/logo.png docs/help.html)
    qt_add_resources(measure-interaction-tests picker_test_icons PREFIX /dsg/icons BASE third_party/dde-control-center/icons FILES third_party/dde-control-center/icons/color_extractor.dci)
    qt_add_resources(measure-backend-tests backend_docs PREFIX / FILES docs/help.html)
    qt_add_executable(measure-annotation-tests tests/AnnotationTests.cpp src/AnnotationSession.h src/Capture.h)
    target_link_libraries(measure-annotation-tests PRIVATE Qt6::Quick Qt6::Widgets Qt6::Test Dtk6::Widget)
    add_test(NAME annotations COMMAND measure-annotation-tests)
    set_tests_properties(annotations PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;DISPLAY=" TIMEOUT 60)
    add_test(NAME backend COMMAND measure-backend-tests)
    add_test(NAME interaction-light COMMAND measure-interaction-tests)
    add_test(NAME interaction-dark COMMAND measure-interaction-tests)
    set_tests_properties(backend interaction-light interaction-dark PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;DISPLAY=" TIMEOUT 60)
    foreach(test_name backend interaction-light interaction-dark)
        file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/test-config/${test_name}")
        set_property(TEST ${test_name} APPEND PROPERTY ENVIRONMENT "XDG_CONFIG_HOME=${CMAKE_CURRENT_BINARY_DIR}/test-config/${test_name}" "XDG_CACHE_HOME=${CMAKE_CURRENT_BINARY_DIR}/test-cache/${test_name}")
    endforeach()
    set_tests_properties(interaction-dark PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;DISPLAY=;MEASURE_TEST_DARK=1;XDG_CONFIG_HOME=${CMAKE_CURRENT_BINARY_DIR}/test-config/interaction-dark;XDG_CACHE_HOME=${CMAKE_CURRENT_BINARY_DIR}/test-cache/interaction-dark")
endif()
