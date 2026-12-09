#!/usr/bin/env python3
# Servidor SMTP mínimo SIN TLS para las pruebas de sistema.
#   plain_smtp.py plain PUERTO REGISTRO  habla SMTP pero rechaza STARTTLS; apunta en
#                                         REGISTRO cada orden recibida, para comprobar
#                                         que monitorsys nunca envía nada sin cifrar.
#   plain_smtp.py hang  PUERTO REGISTRO  acepta conexiones y nunca responde (servidor
#                                         colgado), para comprobar que la vigilancia
#                                         no se retrasa mientras el correo espera.
import socket
import sys
import threading

MODE, PORT, LOG = sys.argv[1], int(sys.argv[2]), sys.argv[3]


def record(command):
    with open(LOG, "a", encoding="utf-8") as out:
        out.write(command + "\n")


def speak_smtp(conn):
    stream = conn.makefile("rwb")

    def say(text):
        stream.write((text + "\r\n").encode())
        stream.flush()

    say("220 prueba ESMTP sin TLS")
    for raw in stream:
        line = raw.decode(errors="replace").strip()
        verb = line.split(" ")[0].upper()
        record(verb)
        if verb == "EHLO":
            say("250-prueba")
            say("250 AUTH PLAIN LOGIN")
        elif verb == "STARTTLS":
            say("454 4.7.0 TLS no disponible")
        elif verb == "QUIT":
            say("221 adiós")
            return
        else:
            say("250 ok")


def handle(conn):
    with conn:
        record("CONEXION")
        if MODE == "hang":
            threading.Event().wait(300)
            return
        try:
            speak_smtp(conn)
        except (OSError, UnicodeError):
            pass  # el cliente intentó TLS o cortó la conexión: es lo esperado


server = socket.socket()
server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
server.bind(("127.0.0.1", PORT))
server.listen()
while True:
    client, _ = server.accept()
    threading.Thread(target=handle, args=(client,), daemon=True).start()
