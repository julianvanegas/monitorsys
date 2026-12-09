# Tests, con la misma estructura que src/. Cada carpeta enlaza solo los módulos que
# prueba (más la plataforma fake cuando la necesita): si un test o un módulo usara
# algo fuera de su capa, no enlazaría. Los de core y apps no tienen código del SO.
find_library(MATH_LIBRARY m)

# Dobles de prueba compartidos.
add_library(ms_test_support STATIC support/fake_transport.c support/recording_channel.c)
target_include_directories(ms_test_support PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/support)
target_link_libraries(ms_test_support PUBLIC ms_core_channel_email)
ms_configure_target(ms_test_support)

add_library(ms_test_screen STATIC support/fake_screen.c)
target_include_directories(ms_test_screen PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/support)
target_link_libraries(ms_test_screen PUBLIC ms_app_monitorsys)
ms_configure_target(ms_test_screen)

# ms_add_tests(CARPETA TESTS nombre... LIBS biblioteca... [DEFINES def...])
function(ms_add_tests dir)
  cmake_parse_arguments(T "" "" "TESTS;LIBS;DEFINES" ${ARGN})
  foreach(name IN LISTS T_TESTS)
    add_executable(${name} ${dir}/${name}.c)
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/support)
    target_link_libraries(${name} PRIVATE ${T_LIBS})
    if(MATH_LIBRARY)
      target_link_libraries(${name} PRIVATE ${MATH_LIBRARY})
    endif()
    target_compile_definitions(${name} PRIVATE ${T_DEFINES})
    ms_configure_target(${name})
    add_test(NAME ${name} COMMAND ${name})
  endforeach()
endfunction()

ms_add_tests(core/base
  TESTS test_str
  LIBS ms_core_base)
ms_add_tests(core/config
  TESTS test_config test_config_write test_keyval
  LIBS ms_core_config ms_platform_fake)
ms_add_tests(core/monitoring
  TESTS test_cpu_sampler test_evaluator test_metric_eval test_pidmap
  LIBS ms_core_monitoring ms_platform_fake)
ms_add_tests(core/alerting
  TESTS test_notifier
  LIBS ms_core_alerting ms_test_support ms_platform_fake)
ms_add_tests(core/channels/log
  TESTS test_alert_format test_channel_log
  LIBS ms_core_channel_log ms_test_support ms_platform_fake)
ms_add_tests(core/channels/email
  TESTS test_email_channel test_mail_format test_smtp_config
  LIBS ms_core_channel_email ms_test_support ms_platform_fake)
ms_add_tests(core/engine
  TESTS test_monitor
  LIBS ms_core_engine ms_test_support ms_platform_fake)
ms_add_tests(apps/monitorsysd
  TESTS test_daemon test_daemon_options
  LIBS ms_app_monitorsysd ms_test_support ms_platform_fake)
ms_add_tests(apps/monitorsysctl
  TESTS test_ctl test_ctl_args
  LIBS ms_app_monitorsysctl ms_test_support ms_platform_fake)
ms_add_tests(apps/monitorsys
  TESTS test_tui_app test_tui_format test_tui_model test_tui_render
  LIBS ms_app_monitorsys ms_test_screen ms_platform_fake)

# Plataforma Linux, contra el kernel real.
if(TARGET ms_platform_linux)
  ms_add_tests(platform/linux
    TESTS test_linux_executor test_linux_files test_linux_procs test_proc_parse
    LIBS ms_platform_linux ms_core_monitoring
    DEFINES _GNU_SOURCE)
  set_tests_properties(test_linux_procs PROPERTIES TIMEOUT 60)
endif()
