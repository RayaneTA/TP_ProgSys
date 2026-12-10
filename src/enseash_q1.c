#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define WELCOME_MESSAGE     "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT              "enseash % "
#define MAX_MESSAGE_LEN     256
#define ERROR_WRITE_FAILED  126
#define SYSCALL_ERROR       -1

/* Writes a message on the given file descriptor. Exits if write fails. */
void write_message(int fd, char *message)
{
    int length = strnlen(message, MAX_MESSAGE_LEN);
    ssize_t written = write(fd, message, length);

    if (written == SYSCALL_ERROR) {
        /* Nothing can be displayed anymore: stop the process */
        _exit(ERROR_WRITE_FAILED);
    }
}

void write_string(char *message)
{
    write_message(STDOUT_FILENO, message);
}

int main(void)
{
    write_string(WELCOME_MESSAGE);
    write_string(PROMPT);
    return EXIT_SUCCESS;
}
