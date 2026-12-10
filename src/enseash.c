#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define WELCOME_MESSAGE "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT          "enseash % "
#define MAX_MESSAGE_LEN 256

static void write_string(const char *message)
{
    write(STDOUT_FILENO, message, strnlen(message, MAX_MESSAGE_LEN));
}

int main(void)
{
    write_string(WELCOME_MESSAGE);
    write_string(PROMPT);
    return EXIT_SUCCESS;
}
