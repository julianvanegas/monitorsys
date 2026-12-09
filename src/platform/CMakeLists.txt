# Implementaciones del contrato de plataforma (core/contract/platform.h). Cada binario
# enlaza una. Son bibliotecas de objetos: el core llama a sus funciones, así que sus
# objetos entran enteros en el binario y el orden de enlazado no importa.

# fake: todo en memoria y con reloj virtual. La usan los tests y las compilaciones
# sin sistema operativo (demuestran que el core no depende de Linux).
add_library(ms_platform_fake OBJECT
  fake/fake_control.c
  fake/fake_executor.c
  fake/fake_files.c
  fake/fake_platform.c
  fake/fake_service.c
)
target_link_libraries(ms_platform_fake PUBLIC ms_core_contract)
ms_configure_target(ms_platform_fake)

# linux: el único lugar del proyecto que conoce /proc, syslog y POSIX.
if(MS_PLATFORM STREQUAL "linux")
  find_package(Threads REQUIRED)
  add_library(ms_platform_linux OBJECT
    linux/linux_executor.c
    linux/linux_files.c
    linux/linux_platform.c
    linux/linux_service.c
    linux/linux_terminal.c
    linux/proc_parse.c
    linux/proc_reader.c
  )
  target_link_libraries(ms_platform_linux PUBLIC ms_core_contract Threads::Threads)
  target_compile_definitions(ms_platform_linux PRIVATE _GNU_SOURCE)
  ms_configure_target(ms_platform_linux)
elseif(NOT MS_PLATFORM STREQUAL "fake")
  message(FATAL_ERROR "MS_PLATFORM desconocida: ${MS_PLATFORM}")
endif()
