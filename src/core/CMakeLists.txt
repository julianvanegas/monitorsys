# Core portable: una biblioteca por módulo. Cada una enlaza solo con la capa
# inmediatamente inferior, así que el grafo de enlace es la arquitectura:
#
#   base ← contract ← config ← monitoring ← alerting ← channels/log
#                                                    ← channels/email
#                                                    ← engine
#
# alerting es el mecanismo (interfaz de canal y reparto); cada canal concreto vive
# en channels/<nombre> y no depende de los demás canales.
#
# Ninguna incluye cabeceras del sistema operativo.
function(ms_core_module name)
  cmake_parse_arguments(M "" "" "SOURCES;DEPENDS" ${ARGN})
  add_library(ms_core_${name} STATIC ${M_SOURCES})
  target_include_directories(ms_core_${name} PUBLIC ${PROJECT_SOURCE_DIR}/src)
  target_link_libraries(ms_core_${name} PUBLIC ${M_DEPENDS})
  ms_configure_target(ms_core_${name})
endfunction()

ms_core_module(base
  SOURCES base/args.c base/buf.c base/error.c base/escape.c base/str.c base/strbuf.c
          base/timefmt.c)

ms_core_module(contract
  SOURCES contract/platform.c contract/proc_list.c
  DEPENDS ms_core_base)

ms_core_module(config
  SOURCES config/config.c config/config_parse.c config/config_paths.c config/config_values.c
          config/config_write.c config/keyval.c
  DEPENDS ms_core_contract)

ms_core_module(monitoring
  SOURCES monitoring/alert.c monitoring/cpu_sampler.c monitoring/evaluator.c
          monitoring/metric.c monitoring/metric_check.c monitoring/metric_eval.c
          monitoring/pidmap.c
  DEPENDS ms_core_config)

ms_core_module(alerting
  SOURCES alerting/notifier.c
  DEPENDS ms_core_monitoring)

ms_core_module(channel_log
  SOURCES channels/log/alert_format.c channels/log/channel_log.c
  DEPENDS ms_core_alerting)

ms_core_module(channel_email
  SOURCES channels/email/email_channel.c channels/email/mail_format.c
          channels/email/smtp_config.c channels/email/smtp_fields.c
  DEPENDS ms_core_alerting)

ms_core_module(engine
  SOURCES engine/monitor.c
  DEPENDS ms_core_alerting)

# El core completo, para quien lo necesita entero.
add_library(ms_core INTERFACE)
target_link_libraries(ms_core INTERFACE ms_core_channel_log ms_core_channel_email ms_core_engine)
