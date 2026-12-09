#!/bin/sh
# Pruebas de sistema de monitorsysd contra systemd y journald reales.
# Uso (dentro del contenedor, como root): tests/system/run.sh
set -u
. "$(dirname "$0")/lib.sh"

echo "== Servicio instalado y habilitado"
check "unidad habilitada para arrancar con el sistema" systemctl is-enabled --quiet monitorsysd
check "servicio activo" wait_active
check "archivo de PID creado" test -s /run/monitorsys.pid
check "el PID del archivo es el del servicio" \
    test "$(cat /run/monitorsys.pid)" = "$(systemctl show -p MainPID --value monitorsysd)"

echo "== smtp.conf no es legible por usuarios sin privilegios"
check "smtp.conf es 0600 root:root" test "$(stat -c '%a %U:%G' /etc/monitorsys/smtp.conf)" = "600 root:root"
check "nobody no puede leer smtp.conf" sh -c '! su -s /bin/sh nobody -c "cat /etc/monitorsys/smtp.conf" 2>/dev/null'
check "monitorsys.conf es 0644 root:root" test "$(stat -c '%a %U:%G' "$CONF")" = "644 root:root"

echo "== CPU sostenida (80 % durante 30 s)"
set_conf "[general]\nintervalo_seg = 2\ncooldown_seg = 600\nhisteresis_pct = 10\n[global]\ncpu_pct_max = 80\ncpu_sostenido_seg = 30\n"
restart_daemon
start=$(now)
su -s /bin/sh nobody -c "exec ms-burn 40 burn-largo" & su_largo=$!
su -s /bin/sh nobody -c "exec ms-burn 20 burn-corto" & su_corto=$!
pid_largo=$(pid_of burn-largo)
pid_corto=$(pid_of burn-corto)
check "procesos de prueba en marcha (PID $pid_largo y $pid_corto)" test -n "$pid_largo" -a -n "$pid_corto"
wait $su_largo $su_corto
sleep 3
line=$(alerts_for_pid "$pid_largo" "$start")
count_largo=$(printf '%s' "$line" | grep -c ALERTA)
check "exactamente una alerta del proceso de 40 s ($count_largo)" test "$count_largo" = 1
alert_at=$(printf '%s' "$line" | head -1 | cut -d' ' -f1)
elapsed=$(seconds_between "$start" "$alert_at")
check "la alerta llega entre 30 y 32 s (${elapsed} s)" in_range "$elapsed" 30 32
for field in fecha= host= "pid=$pid_largo" 'usuario="nobody"' 'comando="ms-burn 40 burn-largo"' \
             metrica=cpu valor= 'umbral="80.0%"' regla=global; do
    check "la alerta contiene $field" sh -c "printf '%s' '$line' | grep -qF -- '$field'"
done
check "ninguna alerta del proceso de 20 s" test -z "$(alerts_for_pid "$pid_corto" "$start")"

echo "== monitorsysctl cambia un umbral y se aplica sin reiniciar el servicio"
set_conf "[general]\nintervalo_seg = 2\n[global]\ncpu_pct_max = 300\n"
restart_daemon
main_before=$(systemctl show -p MainPID --value monitorsysd)
start=$(now)
ms-burn 16 burn-recarga & pid_recarga=$!
sleep 6
check "sin alerta con el umbral de 300 %" test -z "$(alerts_for_pid "$pid_recarga" "$start")"
reload_at=$(now)
check "monitorsysctl set termina bien" sh -c "$CTL set cpu_pct_max 80 >/dev/null"
sleep 5
line=$(alerts_for_pid "$pid_recarga" "$start")
check "alerta tras la recarga, con el umbral nuevo" sh -c "printf '%s' '$line' | grep -qF 'umbral=\"80.0%\"'"
alert_at=$(printf '%s' "$line" | head -1 | cut -d' ' -f1)
delay=$(seconds_between "$reload_at" "${alert_at:-0}")
check "la alerta llega en el ciclo siguiente a la recarga (${delay} s)" in_range "$delay" 0 4.5
check "el registro confirma la recarga" sh -c "journalctl -u monitorsysd --since @${start%.*} -o cat | grep -q 'configuración recargada'"
check "el servicio no se reinició" test "$main_before" = "$(systemctl show -p MainPID --value monitorsysd)"
wait $pid_recarga

echo "== Recarga rechazada: configuración modificable por otros usuarios"
start=$(now)
chmod 0666 "$CONF"
systemctl reload monitorsysd
sleep 1
check "se registra el rechazo como ERR" sh -c "journalctl -u monitorsysd --since @${start%.*} -p err..err -o cat | grep -q 'recarga rechazada'"
check "el servicio sigue activo" systemctl is-active --quiet monitorsysd
chmod 0644 "$CONF"

. "$(dirname "$0")/ctl_mail.sh"
. "$(dirname "$0")/tui.sh"

echo "== Una sola instancia"
out=$(monitorsysd 2>&1); rc=$?
check "una segunda instancia termina con error (código $rc)" test "$rc" = 1
check "y explica el motivo" sh -c "printf '%s' '$out' | grep -q 'ya hay otro monitorsysd'"

echo "== Parada ordenada"
start=$(now)
systemctl stop monitorsysd
check "el servicio se detuvo" sh -c '! systemctl is-active --quiet monitorsysd'
check "se registra la parada" sh -c "journalctl -u monitorsysd --since @${start%.*} -o cat | grep -q 'monitorsysd detenido'"
check "se borró el archivo de PID" test ! -e /run/monitorsys.pid
check "el resultado del servicio es correcto" test "$(systemctl show -p Result --value monitorsysd)" = success
systemctl start monitorsysd

echo
if [ "$FAILURES" -eq 0 ]; then echo "Pruebas de sistema: todas correctas"; else echo "Pruebas de sistema: $FAILURES fallos"; fi
exit "$FAILURES"
