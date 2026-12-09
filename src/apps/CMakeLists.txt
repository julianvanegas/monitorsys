# Los tres binarios. La lógica de cada uno es una biblioteca (ms_app_<nombre>) que se
# prueba con la plataforma fake; el binario solo añade main.c, que une la plataforma
# real y los adaptadores.

# ms_add_app(NOMBRE DESTINO main.c)
function(ms_add_app name destination)
  add_executable(${name} ${name}/main.c)
  target_link_libraries(${name} PRIVATE ms_app_${name} ${ARGN} ms_platform_${MS_PLATFORM})
  target_compile_definitions(${name} PRIVATE MS_VERSION="${PROJECT_VERSION}")
  ms_configure_target(${name})
  install(TARGETS ${name} RUNTIME DESTINATION ${destination})
endfunction()

# monitorsysd: el daemon (root, servicio de systemd).
add_library(ms_app_monitorsysd STATIC
  monitorsysd/daemon.c
  monitorsysd/email_setup.c
  monitorsysd/options.c
)
target_link_libraries(ms_app_monitorsysd PUBLIC
  ms_core_engine ms_core_channel_log ms_core_channel_email)
ms_configure_target(ms_app_monitorsysd)
ms_add_app(monitorsysd ${CMAKE_INSTALL_SBINDIR} ms_adapter_smtp_curl)

# monitorsysctl: administración (root).
add_library(ms_app_monitorsysctl STATIC
  monitorsysctl/ctl.c
  monitorsysctl/ctl_args.c
  monitorsysctl/ctl_config.c
  monitorsysctl/ctl_smtp.c
)
target_link_libraries(ms_app_monitorsysctl PUBLIC ms_core_channel_email)
ms_configure_target(ms_app_monitorsysctl)
ms_add_app(monitorsysctl ${CMAKE_INSTALL_SBINDIR} ms_adapter_smtp_curl)

# monitorsys: la interfaz de terminal (usuario normal). Solo usa el motor: no lleva
# nada del canal de correo.
add_library(ms_app_monitorsys STATIC
  monitorsys/app.c
  monitorsys/format.c
  monitorsys/keys.c
  monitorsys/line_edit.c
  monitorsys/render.c
  monitorsys/tui_model.c
)
target_link_libraries(ms_app_monitorsys PUBLIC ms_core_engine)
ms_configure_target(ms_app_monitorsys)
if(MS_WITH_TUI)
  ms_add_app(monitorsys ${CMAKE_INSTALL_BINDIR} ms_adapter_curses)
endif()
