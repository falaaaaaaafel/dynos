# The installer. Its entry in the list of apps belongs to the image (profile/airootfs/usr/share/applications), because an
# installed dynOS has none; dynos_app() would put it there.
find_package(Qt6 6.8 REQUIRED COMPONENTS Test)
add_library(installer-parts STATIC installer/Setup.cpp installer/Setup.hpp)
target_link_libraries(installer-parts PUBLIC common)
add_executable(dynos-installer installer/main.cpp)
target_link_libraries(dynos-installer PRIVATE installer-parts)
install(TARGETS dynos-installer RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY installer/qml/ DESTINATION ${CMAKE_INSTALL_DATADIR}/dynos/apps/installer)

if(DYNOS_SHELL)
  add_executable(installer-test installer/tests/installer_test.cpp)
  target_compile_definitions(installer-test PRIVATE APPS="${CMAKE_CURRENT_SOURCE_DIR}" DYNOS_SHELL="${DYNOS_SHELL}")
  target_link_libraries(installer-test PRIVATE installer-parts Qt6::Test)
  add_test(NAME installer COMMAND installer-test)
endif()
