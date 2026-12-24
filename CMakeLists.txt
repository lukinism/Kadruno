cmake_minimum_required(VERSION 3.24)
if(CMAKE_HOST_APPLE AND NOT DEFINED CMAKE_OSX_DEPLOYMENT_TARGET)
  # The managed macOS FFmpeg build requires macOS 14 or newer.
  set(CMAKE_OSX_DEPLOYMENT_TARGET "14.0" CACHE STRING "Minimum macOS version")
endif()
project(Kadruno VERSION 0.8.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Quick QuickControls2 Network Sql Widgets Test LinguistTools)
qt_standard_project_setup(REQUIRES 6.8)
set(MEDIA_BACKEND_SOURCES
    src/MediaBackend.hpp src/MediaBackend.cpp
    src/ExportPlan.hpp src/ExportPlan.cpp
    src/FormatSelector.hpp src/FormatSelector.cpp
    src/ThumbnailSelector.hpp src/ThumbnailSelector.cpp
    src/ChannelPlan.hpp src/ChannelPlan.cpp
    src/ChannelPreview.hpp src/ChannelPreview.cpp
)
qt_add_executable(Kadruno src/main.cpp ${MEDIA_BACKEND_SOURCES}
    src/ToolInstaller.hpp src/ToolInstaller.cpp
)
target_compile_definitions(Kadruno PRIVATE
    KADRUNO_VERSION="${PROJECT_VERSION}"
    KADRUNO_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
    KADRUNO_VERSION_MINOR=${PROJECT_VERSION_MINOR}
    KADRUNO_VERSION_PATCH=${PROJECT_VERSION_PATCH})
if(WIN32)
  target_sources(Kadruno PRIVATE src/Kadruno.rc)
  target_link_options(Kadruno PRIVATE
      "/MANIFESTDEPENDENCY:type='win32' name='bin' version='1.0.0.0'")
  add_custom_command(TARGET Kadruno POST_BUILD
      COMMAND ${CMAKE_COMMAND} "-DRUNTIME_ROOT=$<TARGET_FILE_DIR:Kadruno>" -DDEVELOPMENT=ON
              -P "${CMAKE_CURRENT_SOURCE_DIR}/packaging/runtime.cmake" VERBATIM)
  target_include_directories(Kadruno PRIVATE src)
endif()
qt_add_qml_module(Kadruno URI Kadruno VERSION 1.0
    QML_FILES qml/Main.qml qml/UiIcon.qml
    RESOURCES qml/Kadruno.png)
target_link_libraries(Kadruno PRIVATE Qt6::Core Qt6::Gui Qt6::Quick Qt6::QuickControls2 Qt6::Network Qt6::Sql Qt6::Widgets)
set_target_properties(Kadruno PROPERTIES WIN32_EXECUTABLE TRUE)
if(APPLE)
  set_target_properties(Kadruno PROPERTIES
      MACOSX_BUNDLE TRUE
      MACOSX_BUNDLE_GUI_IDENTIFIER "io.github.lukinism.Kadruno"
      MACOSX_BUNDLE_BUNDLE_NAME "Kadruno"
      MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
      MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
      MACOSX_BUNDLE_ICON_FILE "Kadruno.icns")
  target_sources(Kadruno PRIVATE packaging/macos/Kadruno.icns)
  set_source_files_properties(packaging/macos/Kadruno.icns PROPERTIES
      MACOSX_PACKAGE_LOCATION Resources)
endif()
include(GNUInstallDirs)
install(TARGETS Kadruno BUNDLE DESTINATION . RUNTIME DESTINATION .)
qt_generate_deploy_qml_app_script(TARGET Kadruno OUTPUT_SCRIPT deploy_script)
install(SCRIPT ${deploy_script})
if(WIN32)
  install(FILES packaging/qt.conf DESTINATION .)
  install(SCRIPT packaging/runtime.cmake)
endif()
include(CTest)
if(BUILD_TESTING)
  qt_add_executable(media_backend_test tests/MediaBackendTest.cpp src/ToolInstaller.cpp ${MEDIA_BACKEND_SOURCES})
  target_include_directories(media_backend_test PRIVATE src)
  target_link_libraries(media_backend_test PRIVATE Qt6::Widgets Qt6::Sql Qt6::Test Qt6::Quick Qt6::QuickControls2 Qt6::Network)
  # Include the last completed UI assertion in CTest's output on failure.
  add_test(NAME media_backend_test COMMAND media_backend_test -v2)
  qt_add_executable(format_selector_test tests/FormatSelectorTest.cpp src/FormatSelector.hpp src/FormatSelector.cpp)
  target_include_directories(format_selector_test PRIVATE src)
  target_link_libraries(format_selector_test PRIVATE Qt6::Core Qt6::Test)
  add_test(NAME format_selector_test COMMAND format_selector_test)
  qt_add_executable(tool_installer_test tests/ToolInstallerTest.cpp src/ToolInstaller.hpp src/ToolInstaller.cpp)
  target_include_directories(tool_installer_test PRIVATE src)
  target_compile_definitions(tool_installer_test PRIVATE KADRUNO_VERSION="${PROJECT_VERSION}")
  target_link_libraries(tool_installer_test PRIVATE Qt6::Core Qt6::Network Qt6::Test)
  add_test(NAME tool_installer_test COMMAND tool_installer_test)
  qt_add_executable(thumbnail_selector_test tests/ThumbnailSelectorTest.cpp src/ThumbnailSelector.hpp src/ThumbnailSelector.cpp)
  target_include_directories(thumbnail_selector_test PRIVATE src)
  target_link_libraries(thumbnail_selector_test PRIVATE Qt6::Core Qt6::Test)
  add_test(NAME thumbnail_selector_test COMMAND thumbnail_selector_test)
  qt_add_executable(channel_plan_test tests/ChannelPlanTest.cpp src/ChannelPlan.hpp src/ChannelPlan.cpp src/FormatSelector.hpp src/FormatSelector.cpp src/ThumbnailSelector.hpp src/ThumbnailSelector.cpp)
  target_include_directories(channel_plan_test PRIVATE src)
  target_link_libraries(channel_plan_test PRIVATE Qt6::Core Qt6::Test)
  add_test(NAME channel_plan_test COMMAND channel_plan_test)
endif()

set(i18n_targets Kadruno)
if(BUILD_TESTING)
  list(APPEND i18n_targets media_backend_test)
endif()
qt_add_translations(TARGETS ${i18n_targets} SOURCE_TARGETS Kadruno
    TS_FILES translations/kadruno_en.ts RESOURCE_PREFIX "/i18n")
foreach(target IN LISTS i18n_targets)
  qt_add_resources(${target} language_names PREFIX "/" FILES translations/languages_ru.json translations/changelog.json)
endforeach()
