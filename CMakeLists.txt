cmake_minimum_required(VERSION 3.16)
project(monitorsys VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(MS_WERROR   "Tratar los avisos como errores"                 ON)
option(MS_SANITIZE "Compilar con AddressSanitizer + UBSan"     OFF)
option(MS_COVERAGE "Compilar con instrumentación de cobertura"     OFF)
option(MS_TESTS    "Compilar los tests unitarios"                        ON)
option(MS_WITH_CURL "Enviar correo con libcurl"                          ON)
option(MS_WITH_TUI  "Compilar la interfaz monitorsys (necesita ncurses)" ON)

# Módulo de plataforma elegido al compilar: "fake" nunca toca el sistema operativo.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  set(MS_DEFAULT_PLATFORM "linux")
else()
  set(MS_DEFAULT_PLATFORM "fake")
endif()
set(MS_PLATFORM "${MS_DEFAULT_PLATFORM}" CACHE STRING "Módulo de plataforma: linux | fake")
set_property(CACHE MS_PLATFORM PROPERTY STRINGS linux fake)

include(GNUInstallDirs)
include(cmake/BuildOptions.cmake)

# Un CMakeLists.txt por área, de abajo arriba (ver "Arquitectura" en README.md).
add_subdirectory(src/core)
add_subdirectory(src/platform)
add_subdirectory(src/adapters)
add_subdirectory(src/apps)

# Instalación como servicio (Linux): unidad de systemd y configuración de ejemplo.
if(MS_PLATFORM STREQUAL "linux")
  set(MS_CONFIG_DIR "/etc/monitorsys" CACHE PATH "Directorio de configuración instalado")
  set(MS_SYSTEMD_UNIT_DIR "${CMAKE_INSTALL_PREFIX}/lib/systemd/system"
      CACHE PATH "Directorio de unidades de systemd")
  configure_file(packaging/systemd/monitorsysd.service.in
                 ${PROJECT_BINARY_DIR}/monitorsysd.service @ONLY)
  install(FILES ${PROJECT_BINARY_DIR}/monitorsysd.service DESTINATION ${MS_SYSTEMD_UNIT_DIR})
  # La configuración se instala con un script para no sobrescribir la existente.
  install(CODE "set(MS_CONFIG_DIR \"${MS_CONFIG_DIR}\")
set(MS_PACKAGING_DIR \"${PROJECT_SOURCE_DIR}/packaging\")")
  install(SCRIPT packaging/install_config.cmake)
endif()

if(MS_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
