cmake_minimum_required(VERSION 3.21)
project(knowledge-ingest LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core DBus Gui Network Qml Quick QuickControls2 Test)

# Everything but main.cpp, shared by the app and the tests, so each source
# compiles once and a new file in src/ needs no line here.
file(GLOB knowledge-ingest_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM knowledge-ingest_sources ${CMAKE_SOURCE_DIR}/src/main.cpp)
add_library(knowledge-ingest_core STATIC ${knowledge-ingest_sources})
target_include_directories(knowledge-ingest_core PUBLIC src)
target_link_libraries(knowledge-ingest_core PUBLIC
  Qt6::Core Qt6::DBus Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2)
target_compile_options(knowledge-ingest_core PUBLIC -Wall -Wextra)

add_executable(knowledge-ingest src/main.cpp src/resources.qrc)
target_link_libraries(knowledge-ingest PRIVATE knowledge-ingest_core)

# The tests load the real Main.qml, so they carry the resources too.
enable_testing()
add_executable(knowledge-ingest_tests tests/knowledge-ingest_tests.cpp src/resources.qrc)
target_link_libraries(knowledge-ingest_tests PRIVATE knowledge-ingest_core Qt6::Test)
add_test(NAME knowledge-ingest_tests COMMAND knowledge-ingest_tests)
set_tests_properties(knowledge-ingest_tests PROPERTIES
  ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")

# `cmake --install build --prefix ~/.local` puts the app in the launcher
# before it is packaged; a package installs the same files under /usr.
include(GNUInstallDirs)
install(TARGETS knowledge-ingest RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/knowledge-ingest.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES share/knowledge-ingest.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/knowledge-ingest)
