/* Canal del registro del sistema: una línea WARNING por alerta (syslog en Linux). */
#ifndef MS_CORE_CHANNEL_LOG_H
#define MS_CORE_CHANNEL_LOG_H

#include "core/alerting/channel.h"

ms_channel ms_channel_log(void);

#endif
