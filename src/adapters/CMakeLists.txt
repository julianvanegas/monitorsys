# Bibliotecas externas detrás de una interfaz propia. Cambiar de biblioteca solo
# afecta a esta carpeta.

# smtp_curl: implementa ms_mail_transport (core/channels/email) con libcurl, o con
# un transporte nulo que lo explica si se compila sin libcurl.
if(MS_WITH_CURL)
  find_package(CURL REQUIRED)
  add_library(ms_adapter_smtp_curl STATIC smtp_curl/curl_transport.c)
  target_link_libraries(ms_adapter_smtp_curl PUBLIC ms_core_channel_email CURL::libcurl)
else()
  add_library(ms_adapter_smtp_curl STATIC smtp_curl/null_transport.c)
  target_link_libraries(ms_adapter_smtp_curl PUBLIC ms_core_channel_email)
endif()
ms_configure_target(ms_adapter_smtp_curl)

# curses: implementa ms_screen (apps/monitorsys) con ncurses.
if(MS_WITH_TUI)
  set(CURSES_NEED_NCURSES TRUE)
  set(CURSES_NEED_WIDE TRUE)
  find_package(Curses REQUIRED)
  add_library(ms_adapter_curses STATIC curses/curses_screen.c)
  target_include_directories(ms_adapter_curses PUBLIC ${PROJECT_SOURCE_DIR}/src
                             PRIVATE ${CURSES_INCLUDE_DIRS})
  target_link_libraries(ms_adapter_curses PUBLIC ${CURSES_LIBRARIES})
  ms_configure_target(ms_adapter_curses)
endif()
