/*
 * Terminal en Linux. La línea se lee byte a byte con read(2), sin el búfer de
 * stdio, para que una contraseña no quede copiada en memoria ajena. Con eco
 * desactivado, un Ctrl-C restaura la terminal antes de terminar el proceso.
 */
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

#include "platform/linux/linux_parts.h"

static struct termios saved_termios;

static void restore_and_die(int sig) {
    tcsetattr(STDIN_FILENO, TCSANOW, &saved_termios);
    signal(sig, SIG_DFL);
    raise(sig);
}

static bool hide_input(struct sigaction *old_action) {
    if (!isatty(STDIN_FILENO) || tcgetattr(STDIN_FILENO, &saved_termios) != 0) {
        return false;
    }
    struct sigaction action;
    memset(&action, 0, sizeof action);
    action.sa_handler = restore_and_die;
    sigaction(SIGINT, &action, old_action);
    struct termios quiet = saved_termios;
    quiet.c_lflag &= ~(tcflag_t)ECHO;
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &quiet);
    return true;
}

static void show_input(const struct sigaction *old_action) {
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &saved_termios);
    sigaction(SIGINT, old_action, NULL);
    fputs("\n", stderr);
}

/* Lee hasta '\n' o fin de entrada; lo que no cabe en buf se descarta. */
static bool read_raw_line(char *buf, size_t size) {
    size_t len = 0;
    bool got_any = false;
    char c;
    while (read(STDIN_FILENO, &c, 1) == 1) {
        got_any = true;
        if (c == '\n') {
            break;
        }
        if (c != '\r' && len + 1 < size) {
            buf[len++] = c;
        }
    }
    buf[len] = '\0';
    return got_any;
}

bool ms_terminal_read_line(const char *prompt, bool echo, char *buf, size_t size) {
    if (size == 0) {
        return false;
    }
    fputs(prompt, stderr);
    fflush(stderr);
    struct sigaction old_action;
    bool hidden = !echo && hide_input(&old_action);
    bool ok = read_raw_line(buf, size);
    if (hidden) {
        show_input(&old_action);
    }
    return ok;
}

