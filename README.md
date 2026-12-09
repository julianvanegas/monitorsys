# Monitor Sys

Monitor de sistema que avisa al administrador cuando un proceso supera un umbral de CPU, de memoria o de tiempo de CPU.

## Características

- Vigila todos los procesos en cada intervalo (2 s por defecto) y calcula su % de CPU, su
  memoria residente y su tiempo de CPU acumulado.
- Tres umbrales globales, que valen para todos los procesos:
  - CPU sostenida durante N segundos seguidos;
  - memoria residente;
  - tiempo de CPU acumulado.
- Para no repetir avisos usa *cooldown* (no repite la alerta del mismo proceso y métrica durante M
  segundos) e histéresis (la alerta se rearma solo cuando el valor baja del umbral menos un
  margen). Además, hay una lista de procesos excluidos.
- Toda alerta va a syslog con nivel `WARNING`, antes que a cualquier otro canal. Con el correo
  activado, se envía además un correo por ciclo con TLS obligatorio, desde un hilo aparte: un
  servidor lento o caído no retrasa la vigilancia.
- Separación de privilegios: el daemon y la administración necesitan root; la interfaz funciona
  con un usuario normal. La contraseña SMTP vive en un archivo que solo root puede leer y nunca
  aparece en argumentos, registros ni pantallas.

### Para el administrador (root)

**`monitorsysd`: el daemon.** Se ejecuta como servicio de systemd, vigila los procesos y emite
las alertas.

| Orden | Qué hace |
| --- | --- |
| `sudo systemctl enable --now monitorsysd` | arranca el servicio y lo activa al iniciar el sistema |
| `sudo systemctl reload monitorsysd` | vuelve a leer la configuración sin reiniciar (envía `SIGHUP`); si la nueva tiene errores, se rechaza y sigue la anterior |
| `sudo systemctl stop monitorsysd` | parada ordenada: borra el archivo de PID y lo registra |
| `journalctl -u monitorsysd -p warning` | muestra las alertas |

Cada alerta incluye fecha y hora, host, PID, usuario, comando, métrica, valor actual, umbral y
regla (siempre `global`). Opciones del binario: `-c DIR` (directorio de configuración),
`-p RUTA` (archivo de PID), `-h` (ayuda) y `-V` (versión).

**`monitorsysctl`: la administración.** Se niega a ejecutarse si no es root. Cada cambio se
valida con el mismo analizador que usa el daemon y se escribe de forma atómica (archivo temporal
y renombrado). Después pide al daemon que recargue, sin reiniciarlo.

| Orden | Qué hace |
| --- | --- |
| `sudo monitorsysctl show` | muestra la configuración y un resumen del correo, con la contraseña oculta |
| `sudo monitorsysctl set CLAVE VALOR` | cambia una clave de `monitorsys.conf` (ver [Configuración](#configuración)) |
| `sudo monitorsysctl set mem_mb_max 0` | con `0`, quita ese umbral: la métrica deja de vigilarse |
| `sudo monitorsysctl smtp set` | pide uno a uno los campos del correo; la contraseña, sin eco |
| `sudo monitorsysctl test-email` | envía un correo de prueba o muestra el error SMTP exacto |

Ejemplos:

```bash
sudo monitorsysctl set cpu_pct_max 90
sudo monitorsysctl set excluir "systemd, kthreadd"
sudo monitorsysctl set canales "syslog, email"
```

Opciones: `-c DIR` (directorio de configuración), `-p RUTA` (archivo de PID del daemon), `-h`,
`-V`.

### Para cualquier usuario (sin root)

**`monitorsys`: la interfaz de terminal.** Muestra una tabla de procesos que se refresca en
cada intervalo, con una cabecera de totales del sistema: CPU, memoria y carga. Usa el mismo
evaluador que el daemon con los umbrales de `monitorsys.conf`, que solo lee.

- En amarillo, los procesos que superan un umbral en este momento.
- En rojo, los que tienen una alerta activa (exceso sostenido).
- La columna EXCESO dice qué métrica se supera: `CPU`, `MEM` o `TCPU` (`!` = alerta activa).

```bash
monitorsys          # refresco con el intervalo de la configuración
monitorsys -i 1     # refresco cada segundo
```

| Tecla | Acción |
| --- | --- |
| `c` `m` `p` `t` | ordena por %CPU, memoria, PID o tiempo de CPU (otra vez: invierte el sentido) |
| `u` | filtra por usuario (vacío: quita el filtro) |
| `/` | filtra por texto del comando, sin distinguir mayúsculas (vacío: quita el filtro) |
| flechas, RePág, AvPág, Inicio, Fin | mueve la selección |
| `r` | vuelve a leer los umbrales de `monitorsys.conf` |
| `q` | sale |

Opciones: `-c DIR` (directorio de configuración), `-i SEG` (intervalo de refresco), `-h`, `-V`.

## Arquitectura

```text
src/apps/        los tres binarios
   │  usan
   ▼
src/core/        lógica portable, sin código del sistema operativo
   ▲  implementan sus interfaces
   │
src/platform/    linux (real) y fake (tests)      src/adapters/   libcurl (SMTP) y ncurses (TUI)
```

El detalle de cada archivo de `src/`, el flujo entre ellos y los aspectos relevantes del sistema
están en [ARQUITECTURA.md](ARQUITECTURA.md).

Los `main.c` solo leen las opciones, inician la plataforma y pasan los adaptadores a la lógica
del binario. La plataforma no se elige en ejecución: CMake enlaza `linux` o `fake` según
`-DMS_PLATFORM`, y cada binario lleva exactamente una. Por eso la lógica de cada binario es una
biblioteca que se puede probar entera con `fake`.

### Estructura del repositorio

```text
.
├── CMakeLists.txt          compilación: opciones, áreas e instalación
├── cmake/
│   └── BuildOptions.cmake  avisos, sanitizers y cobertura comunes a todos los targets
├── README.md               este documento
├── ARQUITECTURA.md         archivo por archivo, flujos y aspectos relevantes
├── packaging/
│   ├── etc/                monitorsys.conf y smtp.conf de ejemplo (se instalan en /etc/monitorsys)
│   ├── systemd/            plantilla de la unidad monitorsysd.service
│   └── install_config.cmake  instala la configuración sin sobrescribir la existente
├── src/
│   ├── core/               lógica portable (sin código del sistema operativo)
│   │   ├── base/           cadenas acotadas, búferes, errores, escapado de texto, fechas
│   │   ├── contract/       contrato de plataforma (platform.h) y tipos normalizados
│   │   ├── config/         monitorsys.conf: lector clave = valor, tabla de claves, escritura
│   │   ├── monitoring/     % de CPU, exclusiones, máquina de estados de cada métrica, alertas
│   │   ├── alerting/       interfaz de canal y reparto de alertas en orden
│   │   ├── channels/log/   canal syslog (siempre activo, siempre primero)
│   │   ├── channels/email/ smtp.conf, formato del correo y canal asíncrono
│   │   └── engine/         un ciclo: recolectar → medir CPU → evaluar → notificar
│   ├── platform/
│   │   ├── linux/          /proc, syslog, archivos, señales, archivo de PID, hilo de correo, terminal
│   │   └── fake/           todo en memoria y con reloj virtual (para los tests)
│   ├── adapters/
│   │   ├── smtp_curl/      transporte SMTP con libcurl (o uno nulo sin libcurl)
│   │   └── curses/         pantalla de la TUI con ncurses
│   └── apps/
│       ├── monitorsysd/    daemon: bucle, recarga y parada, activación del correo
│       ├── monitorsysctl/  administración: show, set, smtp set, test-email
│       └── monitorsys/     TUI: modelo, orden y filtros, teclas, dibujo
└── tests/                  misma estructura que src/
    ├── core/ apps/ platform/linux/   tests unitarios (un ejecutable por archivo)
    ├── support/            dobles de prueba: transporte SMTP, canal y pantalla falsos
    └── system/             pruebas de sistema con systemd y journald reales
```

### Módulos del core

Cada módulo depende solo de los que están por encima en esta tabla:

| Módulo | ¿Qué hace? |
| --- | --- |
| `base` | cadenas acotadas, búferes, errores en español, escapado de texto, fechas |
| `contract` | funciones que implementa cada plataforma y tipos normalizados (ns, bytes, usuarios por nombre) |
| `config` | leer, validar y escribir `monitorsys.conf` (una tabla con las nueve claves) |
| `monitoring` | % de CPU, exclusiones, máquina de estados (sostenido, cooldown, histéresis), alertas |
| `alerting` | el mecanismo de notificación: interfaz `ms_channel` y reparto en orden |
| `channels/log` | canal syslog, siempre activo y siempre primero |
| `channels/email` | `smtp.conf`, correos RFC 5322 y canal asíncrono |
| `engine` | un ciclo: recolectar → medir CPU → evaluar → notificar |

Los canales dependen de `alerting`, nunca unos de otros, y `engine` no depende de ningún canal.
Por eso la interfaz `monitorsys` no lleva dentro nada de SMTP ni de contraseñas. Un canal nuevo
(webhook, `wall`…) sería una carpeta más en `channels/`, sin tocar el evaluador ni el
recolector.

Las dependencias se hacen cumplir con CMake: cada módulo es una biblioteca que enlaza solo con
las que tiene permitidas, y cada carpeta de tests enlaza solo lo que prueba.

### Contrato de plataforma (`src/core/contract/platform.h`)

Son funciones normales que implementa cada plataforma:

| Grupo | Funciones | ¿Para qué? |
| --- | --- | --- |
| ciclo de vida | `ms_platform_init`, `ms_platform_shutdown` | preparar y liberar la plataforma |
| procesos | `ms_proc_read_all`, `ms_sys_read_totals` | enumerar procesos y leer totales del sistema |
| reloj | `ms_clock_now_ns`, `ms_clock_wall_s` | reloj monótono (mismo origen que el inicio de los procesos) y hora real |
| registro | `ms_log_write` (y `ms_logf`) | registro del sistema |
| entorno | `ms_env_hostname`, `ms_env_is_admin`, `ms_env_config_dir`, `ms_env_pid_file` | host, privilegios y rutas |
| archivos | `ms_file_read`, `ms_file_write_atomic`, `ms_file_check_secure` | leer, escribir de forma atómica y comprobar propietario y permisos |
| servicio | `ms_service_init_signals`, `ms_service_wait`, `ms_service_*_pid_file`, `ms_service_request_reload` | señales de recarga y parada, archivo de PID |
| segundo plano | `ms_executor_submit` | enviar correo sin bloquear |
| terminal | `ms_terminal_read_line` | leer sin eco (contraseñas) |

## Requisitos previos

- Linux con systemd (para instalarlo como servicio) y `/proc`.
- Un compilador C11 (gcc o clang) y CMake ≥ 3.16. Ninja es opcional.
- libcurl con OpenSSL, para el correo.
- ncurses con soporte de caracteres anchos, para la interfaz.

En Debian o Ubuntu:

```bash
sudo apt install build-essential cmake ninja-build libcurl4-openssl-dev libncurses-dev
```

Sin libcurl se puede compilar con `-DMS_WITH_CURL=OFF`, sin correo. Sin ncurses, con
`-DMS_WITH_TUI=OFF`, sin interfaz.

## Configuración

La configuración está en dos archivos de `/etc/monitorsys/`, con una clave por línea
(`clave = valor`) y sin comentarios:

| Archivo | Propietario y permisos | Contenido |
| --- | --- | --- |
| `monitorsys.conf` | root, 0644 (lo lee cualquiera) | funcionamiento del monitor y umbrales |
| `smtp.conf` | root, 0600 (solo root) | servidor, puerto, TLS, usuario, contraseña y destinatarios |

La instalación crea los dos a partir de `packaging/etc/` y nunca sobrescribe los que ya existen.
Lo normal es editarlos con `monitorsysctl`. Si se editan a mano, hay que recargar el daemon
después.

### `monitorsys.conf`

```ini
intervalo_seg     = 2
cooldown_seg      = 600
histeresis_pct    = 10
canales           = syslog, email
excluir           = systemd, kthreadd
cpu_pct_max       = 80
cpu_sostenido_seg = 30
mem_mb_max        = 2048
cputime_max_seg   = 3600
```

| Clave | Qué hace | Valores | Por defecto |
| --- | --- | --- | --- |
| `intervalo_seg` | cada cuántos segundos se miden los procesos | 1–3600 | 2 |
| `cooldown_seg` | tiempo mínimo antes de repetir la alerta del mismo proceso y métrica | 0–604800 | 600 |
| `histeresis_pct` | cuánto debe bajar el valor, en % del umbral, para poder alertar de nuevo | 0–99 | 10 |
| `canales` | por dónde se avisa: `syslog` (siempre) y opcionalmente `email` | `syslog`, `email` | `syslog` |
| `excluir` | procesos que no se vigilan, por su nombre o el de su ejecutable | lista separada por comas | ninguno |
| `cpu_pct_max` | umbral de CPU; 100 = un núcleo completo | > 0, o `0` para quitarlo | sin umbral |
| `cpu_sostenido_seg` | segundos seguidos por encima de `cpu_pct_max` antes de alertar | 0–86400 | 0 |
| `mem_mb_max` | umbral de memoria residente, en MB | ≥ 1, o `0` para quitarlo | sin umbral |
| `cputime_max_seg` | umbral de tiempo de CPU acumulado, en segundos | ≥ 1, o `0` para quitarlo | sin umbral |

- **Umbrales**: valen para todos los procesos. Una métrica sin umbral no se vigila.
- **Histéresis**: tras una alerta, la métrica se rearma cuando el valor baja del umbral menos
  `histeresis_pct` % del umbral. Por ejemplo, con un umbral de 80 % y una histéresis de 10, se
  rearma por debajo de 72 %.
- **Formato con secciones**: también se acepta el archivo con las cabeceras `[general]`
  y `[global]`, que se ignoran.
- **Seguridad**: el daemon rechaza un `monitorsys.conf` que no sea de root o que otro usuario
  pueda modificar. Los errores indican la línea, la clave, el valor y el motivo.

### `smtp.conf`

```ini
servidor = smtp.example.com
puerto   = 587
tls      = starttls
usuario  = alertas@example.com
password = ********
destino  = admin@example.com, guardia@example.com
```

| Campo | Qué es |
| --- | --- |
| `servidor`, `puerto` | servidor SMTP (465 por defecto) |
| `tls` | `smtps` (TLS desde la conexión) o `starttls`; sin TLS no se envía correo |
| `usuario` | cuenta con la que se autentica; también es el remitente |
| `password` | contraseña de esa cuenta |
| `destino` | una o varias direcciones separadas por comas (como máximo 16) |

Este archivo se rellena con `sudo monitorsysctl smtp set` y después se activa el canal con
`sudo monitorsysctl set canales "syslog, email"`. El daemon rechaza un `smtp.conf` que otros
usuarios puedan leer.

## Ejecución local

Compilar e instalar como servicio:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
sudo cmake --install build
sudo systemctl daemon-reload
sudo systemctl enable --now monitorsysd
```

Se instalan:
- `monitorsysd` y `monitorsysctl` en `/usr/local/sbin`;
- `monitorsys` en `/usr/local/bin`;
- la unidad en `/usr/local/lib/systemd/system`;
- la configuración de ejemplo en `/etc/monitorsys/`.

Para probarlo:

```bash
sudo monitorsysctl set cpu_pct_max 50      # umbral bajo para provocar una alerta
yes > /dev/null &                          # un proceso que ocupa un núcleo
journalctl -u monitorsysd -f               # la alerta aparece en unos segundos
monitorsys                                 # el proceso aparece resaltado en la interfaz
kill %1
```

Para ejecutar el daemon recién compilado sin instalarlo, se detiene el servicio y se lanza en
primer plano. Usa la configuración de `/etc/monitorsys/` y registra en el journal:

```bash
sudo systemctl stop monitorsysd
sudo ./build/src/apps/monitorsysd          # Ctrl+C para terminar
./build/src/apps/monitorsys                # la interfaz, sin sudo
```

## Test

### Tests unitarios

Cubren el core, los tres programas y la plataforma Linux, en 27 ejecutables con la misma
estructura que `src/`. Los del core y de los programas usan la plataforma `fake`: no tocan el
sistema y su reloj es virtual, así que un sostenido de 30 s se prueba en milisegundos.

```bash
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
```

Variantes útiles:

| Opción de CMake | Para qué |
| --- | --- |
| `-DMS_PLATFORM=fake` | compila el core y los programas sin código de Linux (23 tests; demuestra que el core es portable) |
| `-DMS_SANITIZE=ON` | AddressSanitizer + UBSan |
| `-DMS_COVERAGE=ON` | instrumentación de cobertura (gcov/gcovr) |
| `-DMS_WERROR=OFF` | no tratar los avisos como errores (por defecto sí) |
| `-DMS_TESTS=OFF` | compilar sin tests |

### Pruebas de sistema

`tests/system/run.sh` prueba el servicio instalado con systemd y journald reales:
- arranque y archivo de PID;
- la CPU sostenida (alerta entre los 30 y 32 s), las ráfagas cortas que no deben alertar y la recarga en caliente;
- el rechazo de usuarios sin privilegios y los permisos de `smtp.conf`;
- que un servidor SMTP colgado no retrasa la vigilancia;
- que sin TLS no se envía correo;
- la interfaz en una terminal real como usuario sin privilegios;
- una sola instancia del daemon;
- la parada ordenada.

Necesita una máquina o un contenedor Linux con systemd y python3, con monitorsys
instalado como servicio y la herramienta de carga compilada:

```bash
sudo cc -O1 -o /usr/local/bin/ms-burn tests/system/burn.c
sudo sh tests/system/run.sh
```

### Correo con un servidor real

```bash
sudo monitorsysctl smtp set
sudo monitorsysctl test-email
sudo monitorsysctl set canales "syslog, email"
sudo monitorsysctl set cpu_pct_max 50
yes > /dev/null &
```

`smtp set` pide los datos de tu servidor. `test-email` debe llegar a los destinatarios o mostrar
el error SMTP exacto. Tras las tres últimas órdenes llega un correo de alerta con el proceso
`yes`.
