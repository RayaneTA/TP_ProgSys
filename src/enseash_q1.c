#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define WELCOME_MESSAGE     "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT              "enseash % "
#define MAX_MESSAGE_LEN     256
#define ERROR_WRITE_FAILED  126
#define SYSCALL_ERROR       -1

/* Writes message on fd (STDOUT_FILENO or STDERR_FILENO). Stops if write fails. */
void write_string(int fd, char *message)
{
    int length = strnlen(message, MAX_MESSAGE_LEN);

    if (write(fd, message, length) == SYSCALL_ERROR) {
        _exit(ERROR_WRITE_FAILED);
    }
}

int main(void)
{
    write_string(STDOUT_FILENO, WELCOME_MESSAGE);
    write_string(STDOUT_FILENO, PROMPT);
    return EXIT_SUCCESS;
}
