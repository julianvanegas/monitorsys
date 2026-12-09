#!/bin/sh
# Funciones comunes de las pruebas de sistema. Se ejecutan como root dentro de
# un contenedor con systemd y el daemon instalado como servicio.

CONF=/etc/monitorsys/monitorsys.conf
SMTP_CONF=/etc/monitorsys/smtp.conf
CTL=/usr/local/sbin/monitorsysctl
FAILURES=0

ok()   { echo "  ok   $*"; }
fail() { echo "  FALLO $*"; FAILURES=$((FAILURES + 1)); }

# check DESCRIPCIÓN ORDEN...: ejecuta la orden y registra el resultado.
check() {
    desc=$1; shift
    if "$@"; then ok "$desc"; else fail "$desc"; fi
}

# Escribe monitorsys.conf (interpreta \n) con los permisos que exige el daemon.
set_conf() {
    printf "$1" > "$CONF"
    chown root:root "$CONF"
    chmod 0644 "$CONF"
}

now() { date +%s.%N; }

# contains TEXTO FRAGMENTO: true si el texto contiene el fragmento literal.
contains() { printf '%s' "$1" | grep -qF -- "$2"; }

# PID del proceso cuyo nombre corto es $1 (su queda como padre, así que $! no sirve).
pid_of() {
    for _ in $(seq 1 25); do
        p=$(pgrep -x "$1" | head -1)
        [ -n "$p" ] && { echo "$p"; return 0; }
        sleep 0.1
    done
    return 1
}

# Líneas del daemon en el journal desde un instante (epoch), con marca de tiempo.
journal_since() {
    journalctl -u monitorsysd --since "@${1%.*}" -o short-unix --no-pager 2>/dev/null
}

# Alertas (prioridad WARNING) de un PID desde un instante.
alerts_for_pid() {
    journalctl -u monitorsysd --since "@${2%.*}" -p warning..warning -o short-unix \
        --no-pager 2>/dev/null | grep "ALERTA" | grep " pid=$1 "
}

# Segundos transcurridos entre dos marcas epoch con decimales.
seconds_between() { echo "$1 $2" | awk '{ printf "%.2f", $2 - $1 }'; }

# true si $1 está en [$2, $3].
in_range() { echo "$1 $2 $3" | awk '{ exit !($1 >= $2 && $1 <= $3) }'; }

wait_active() {
    for _ in $(seq 1 50); do
        systemctl is-active --quiet monitorsysd && return 0
        sleep 0.2
    done
    return 1
}

restart_daemon() {
    systemctl restart monitorsysd
    wait_active
    sleep 2.5 # primer ciclo de referencia
}

# Espera hasta $2 segundos a que el journal del daemon contenga $1 desde el instante $3.
wait_journal() {
    for _ in $(seq 1 "$2"); do
        journalctl -u monitorsysd --since "@${3%.*}" -o cat --no-pager | grep -qF -- "$1" && return 0
        sleep 1
    done
    return 1
}

# Configura smtp.conf con monitorsysctl, como lo haría el administrador.
smtp_set() { # servidor puerto tls
    printf '%s\n%s\n%s\nalertas@example.com\nclave-de-prueba\nadmin@example.com\n' "$1" "$2" "$3" \
        | "$CTL" smtp set >/dev/null 2>&1
}
