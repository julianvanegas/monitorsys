#!/bin/sh
# Prueba de la TUI en una terminal real (pseudoterminal con script) como usuario
# sin privilegios. Se incluye desde run.sh.

echo "== La TUI funciona como usuario normal en una terminal real"
TUI=/usr/local/bin/monitorsys
OUT=/tmp/tui-salida.txt
ms-burn 12 burn-tui & tui_burn=$!
# Teclas: esperar dos refrescos, filtrar por "burn-tui", ordenar por PID y salir.
( sleep 5; printf '/'; sleep 0.3; printf 'burn-tui\r'; sleep 0.5; printf 'p'; sleep 0.5; printf 'q' ) |
    su -s /bin/sh nobody -c "TERM=xterm-256color LANG=C.UTF-8 COLUMNS=140 LINES=30 \
        script -qfec '$TUI' /dev/null" > "$OUT" 2>&1
rc=$?
wait $tui_burn
check "la TUI termina bien al pulsar q (código $rc)" test "$rc" = 0
check "muestra la cabecera con los totales" grep -q "monitorsys en" "$OUT"
check "muestra la tabla de procesos" grep -q "COMANDO" "$OUT"
check "aplica el filtro de texto" grep -q "texto=burn-tui" "$OUT"
# ncurses solo reescribe lo que cambia: de "%CPU (mayor primero)" a "PID (menor primero)"
# escribe "PID (men" y reutiliza "or primero", que ya estaba en pantalla.
check "ordena por PID al pulsar p" grep -q "PID (men" "$OUT"
pct=$(sed 's/\x1b\[[0-9;?]*[a-zA-Z]//g' "$OUT" | grep "burn-tui" | grep -o ' [0-9]\{1,3\}\.[0-9] ' | tail -1 | tr -d ' ')
check "el proceso ocupado se muestra entre 95 y 105 % (${pct:-?} %)" in_range "${pct:-0}" 95 105
check "restaura la terminal al salir" sh -c "grep -q \"$(printf '\033')\[?1049l\" '$OUT'"
check "sin errores en pantalla" sh -c '! grep -q "Error" '"$OUT"
