# Vault: everything but main.cpp is a library, so that the tests can use it.
find_package(Qt6 6.8 REQUIRED COMPONENTS Concurrent DBus Test)
file(GLOB vault_parts CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/vault/core/*.?pp ${CMAKE_CURRENT_SOURCE_DIR}/vault/model/*.?pp)
add_library(vault-parts STATIC ${vault_parts})
target_compile_options(vault-parts PRIVATE -Wall -Wextra)
target_link_libraries(vault-parts PUBLIC Qt6::Quick Qt6::Concurrent Qt6::DBus)

dynos_app(Vault LIBRARIES vault-parts)
# D-Bus goes by the Name in a file, not by the name of the file: so this one does not clash with other file managers.
install(DIRECTORY vault/dbus/ DESTINATION ${CMAKE_INSTALL_DATADIR}/dbus-1/services)

foreach(part files deeds tools lists model)
  add_executable(vault-${part}-test vault/tests/${part}_test.cpp)
  target_link_libraries(vault-${part}-test PRIVATE vault-parts Qt6::Test)
  add_test(NAME vault-${part} COMMAND vault-${part}-test)
endforeach()

# The app as a whole, where the parts of the desktop that its QML takes are at hand.
# To play the desktop that takes the menus one needs the private part of Qt, which some systems keep apart.
find_package(Qt6GuiPrivate QUIET)
if(TARGET Qt6::GuiPrivate)
  set(menubar menubar)
endif()
set(shell ${CMAKE_CURRENT_SOURCE_DIR}/../../profile/airootfs/usr/share/dynos/shell)
if(EXISTS ${shell})
  foreach(part ui window ${menubar})
    add_executable(vault-${part}-test vault/tests/${part}_test.cpp)
    target_compile_definitions(vault-${part}-test PRIVATE VAULT_SOURCE="${CMAKE_CURRENT_SOURCE_DIR}/vault" DYNOS_SHELL="${shell}")
    target_link_libraries(vault-${part}-test PRIVATE common vault-parts Qt6::Test)
    add_test(NAME vault-${part} COMMAND vault-${part}-test)
  endforeach()
  if(TARGET Qt6::GuiPrivate)
    target_link_libraries(vault-menubar-test PRIVATE Qt6::GuiPrivate)
  endif()
endif()
