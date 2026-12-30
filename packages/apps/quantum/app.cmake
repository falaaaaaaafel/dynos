# The core knows nothing of windows and is what the tests look at.
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
  pkg_check_modules(VTERM IMPORTED_TARGET vterm)
endif()
if(VTERM_FOUND)
  add_library(quantum-vterm INTERFACE)
  target_link_libraries(quantum-vterm INTERFACE PkgConfig::VTERM)
elseif(VTERM_SOURCE)           # an unpacked libvterm 0.3, for a computer that has no package of it
  enable_language(C)
  file(GLOB vterm_files ${VTERM_SOURCE}/src/*.c)
  add_library(quantum-vterm STATIC ${vterm_files})
  target_include_directories(quantum-vterm PUBLIC ${VTERM_SOURCE}/include PRIVATE ${VTERM_SOURCE}/src)
elseif(APPLE)
  message(STATUS "Quantum is left out: no libvterm. Give its folder with -DVTERM_SOURCE=")
  return()
else()
  message(FATAL_ERROR "Quantum needs libvterm")
endif()

set(quantum ${CMAKE_CURRENT_LIST_DIR})
add_library(quantum-core STATIC
  ${quantum}/src/Cells.cpp ${quantum}/src/History.cpp ${quantum}/src/Sieve.cpp ${quantum}/src/Screen.cpp ${quantum}/src/Words.cpp
  ${quantum}/src/Paper.cpp ${quantum}/src/Finder.cpp ${quantum}/src/Pick.cpp ${quantum}/src/Keys.cpp ${quantum}/src/Pty.cpp ${quantum}/src/Pty.hpp)
target_include_directories(quantum-core PUBLIC ${quantum}/src)
target_link_libraries(quantum-core PUBLIC Qt6::Core Qt6::Gui quantum-vterm)
target_compile_options(quantum-core PRIVATE -Wall -Wextra)

foreach(test screen text pty)
  add_executable(quantum-${test}-test ${quantum}/tests/${test}_test.cpp)
  target_link_libraries(quantum-${test}-test PRIVATE quantum-core)
  target_compile_options(quantum-${test}-test PRIVATE -Wall -Wextra)
  add_test(NAME quantum-${test} COMMAND quantum-${test}-test)
endforeach()

# The item that shows it, and the program.
find_package(Qt6 REQUIRED COMPONENTS DBus Network)
add_library(quantum-view STATIC
  ${quantum}/src/Boxes.cpp ${quantum}/src/Glyphs.cpp ${quantum}/src/Sheet.cpp ${quantum}/src/Theme.cpp ${quantum}/src/Page.cpp
  ${quantum}/src/Probe.cpp ${quantum}/src/Session.cpp ${quantum}/src/Session.hpp
  ${quantum}/src/Term.cpp ${quantum}/src/TermInput.cpp ${quantum}/src/TermText.cpp ${quantum}/src/Term.hpp
  ${quantum}/src/Host.cpp ${quantum}/src/Host.hpp ${quantum}/src/Prepare.cpp)
target_link_libraries(quantum-view PUBLIC quantum-core Qt6::Qml Qt6::Quick Qt6::DBus Qt6::Network)
target_compile_options(quantum-view PRIVATE -Wall -Wextra)

foreach(test view logic window)
  add_executable(quantum-${test}-test ${quantum}/tests/${test}_test.cpp)
  target_link_libraries(quantum-${test}-test PRIVATE quantum-view common)
  target_compile_definitions(quantum-${test}-test PRIVATE QUANTUM_SOURCE="${quantum}" DYNOS_SHELL="${DYNOS_SHELL}")
  target_compile_options(quantum-${test}-test PRIVATE -Wall -Wextra)
  add_test(NAME quantum-${test} COMMAND quantum-${test}-test)
  set_tests_properties(quantum-${test} PROPERTIES SKIP_RETURN_CODE 77)
endforeach()

dynos_app(Quantum LIBRARIES quantum-view)

# What this computer is, for a new window.
add_library(spectrum-facts STATIC ${quantum}/spectrum/Facts.cpp)
target_compile_options(spectrum-facts PRIVATE -Wall -Wextra)
add_executable(spectrum ${quantum}/spectrum/main.cpp)
target_link_libraries(spectrum PRIVATE spectrum-facts)
target_compile_options(spectrum PRIVATE -Wall -Wextra)
install(TARGETS spectrum RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
add_executable(quantum-spectrum-test ${quantum}/tests/spectrum_test.cpp)
target_link_libraries(quantum-spectrum-test PRIVATE quantum-core spectrum-facts)
target_compile_options(quantum-spectrum-test PRIVATE -Wall -Wextra)
add_test(NAME quantum-spectrum COMMAND quantum-spectrum-test $<TARGET_FILE:spectrum>)

if(QUANTUM_PICTURES)           # draws real sessions in memory, to look at; needs the private parts of Qt
  set(QT_NO_PRIVATE_MODULE_WARNING ON)
  find_package(Qt6 REQUIRED COMPONENTS GuiPrivate OpenGL)
  add_executable(quantum-picture ${quantum}/tests/picture.cpp)
  target_link_libraries(quantum-picture PRIVATE quantum-view common Qt6::GuiPrivate Qt6::OpenGL)
endif()
