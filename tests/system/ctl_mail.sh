#!/bin/sh
# Pruebas de sistema de monitorsysctl y del correo. Se incluye desde run.sh.

echo "== Un usuario sin privilegios no puede cambiar la configuración"
before=$(sha256sum "$CONF")
out=$(su -s /bin/sh nobody -c "$CTL set cpu_pct_max 1" 2>&1); rc=$?
check "monitorsysctl termina con error (código $rc)" test "$rc" = 1
check "explica que hace falta ser administrador" contains "$out" "solo el administrador"
check "la configuración no cambió" test "$before" = "$(sha256sum "$CONF")"

echo "== monitorsysctl: valores inválidos y smtp set"
out=$("$CTL" set mem_mb_max mucho 2>&1); rc=$?
echo "       mensaje: $out"
check "un valor inválido termina con error (código $rc)" test "$rc" = 1
check "y dice qué valor falló y por qué" contains "$out" "'mem_mb_max' = 'mucho': debe ser un entero"
check "la configuración sigue intacta" test "$before" = "$(sha256sum "$CONF")"
check "smtp set con la contraseña por la entrada estándar" smtp_set 127.0.0.1 2525 starttls
check "smtp.conf queda 0600 root:root" test "$(stat -c '%a %U:%G' "$SMTP_CONF")" = "600 root:root"
check "show no muestra la contraseña" sh -c "! $CTL show | grep -q clave-de-prueba"

echo "== Sin TLS no se envía correo"
python3 "$(dirname "$0")/plain_smtp.py" plain 2525 /tmp/smtp-plain.log & plain_pid=$!
sleep 0.5
out=$("$CTL" test-email 2>&1); rc=$?
check "test-email con starttls falla si el servidor no ofrece TLS (código $rc)" test "$rc" = 1
echo "       mensaje: $(printf '%s' "$out" | tail -1)"
check "el servidor recibió la conexión" grep -q CONEXION /tmp/smtp-plain.log
check "pero nunca credenciales ni mensaje (AUTH/MAIL/DATA)" sh -c '! grep -qE "^(AUTH|MAIL|RCPT|DATA)" /tmp/smtp-plain.log'
smtp_set 127.0.0.1 2525 smtps
out=$("$CTL" test-email 2>&1); rc=$?
check "test-email con smtps contra un servidor sin TLS también falla (código $rc)" test "$rc" = 1
echo "       mensaje: $(printf '%s' "$out" | tail -1)"
check "sigue sin recibir AUTH/MAIL/DATA" sh -c '! grep -qE "^(AUTH|MAIL|RCPT|DATA)" /tmp/smtp-plain.log'
kill $plain_pid

echo "== Servidor SMTP colgado; la vigilancia sigue sin retraso"
python3 "$(dirname "$0")/plain_smtp.py" hang 2527 /tmp/smtp-hang.log & hang_pid=$!
sleep 0.5
smtp_set 127.0.0.1 2527 starttls
set_conf "[general]\nintervalo_seg = 2\ncooldown_seg = 600\ncanales = syslog, email\n[global]\ncpu_pct_max = 80\n"
start=$(now)
restart_daemon
check "el registro confirma que el correo está activo" wait_journal "correo activado: 127.0.0.1:2527" 3 "$start"
ms-burn 50 burn-smtp-a & pid_a=$!
sleep 6
b_start=$(now)
ms-burn 10 burn-smtp-b & pid_b=$!
sleep 5
check "alerta en syslog del primer proceso" test -n "$(alerts_for_pid "$pid_a" "$start")"
check "el envío del primer correo está colgado en el servidor" grep -q CONEXION /tmp/smtp-hang.log
line_b=$(alerts_for_pid "$pid_b" "$start")
b_at=$(printf '%s' "$line_b" | head -1 | cut -d' ' -f1)
delay=$(seconds_between "$b_start" "${b_at:-0}")
check "el segundo proceso se alerta a tiempo mientras tanto (${delay} s)" in_range "$delay" 0 4.5
check "el fallo de correo queda registrado como ERR" sh -c "journalctl -u monitorsysd --since @${start%.*} -p err..err -o cat | grep -q 'no se pudo enviar el correo' || (sleep 40; journalctl -u monitorsysd --since @${start%.*} -p err..err -o cat | grep -q 'no se pudo enviar el correo')"
echo "       $(journalctl -u monitorsysd --since @${start%.*} -p err..err -o cat | grep 'no se pudo enviar' | head -1)"
check "el servicio sigue activo" systemctl is-active --quiet monitorsysd
kill $hang_pid 2>/dev/null
wait $pid_a $pid_b 2>/dev/null
