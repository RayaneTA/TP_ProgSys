#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

#define WELCOME_MESSAGE   "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT            "enseash % "
#define FORK_ERROR        "Error: fork failed\n"
#define COMMAND_NOT_FOUND "Command not found\n"
#define GOODBYE_MESSAGE   "Bye bye...\n"
#define NEWLINE           "\n"
#define EXIT_COMMAND      "exit"
#define MAX_MESSAGE_LEN   256
#define MAX_COMMAND_LEN   128

void write_string(char *message)
{
    int length = strnlen(message, MAX_MESSAGE_LEN);
    write(STDOUT_FILENO, message, length);
}

void execute_command(char *command)
{
    pid_t pid = fork();

    if (pid == -1) {
        write_string(FORK_ERROR);
        return;
    }

    if (pid == 0) {
        /* Child: becomes the command. Only returns if the command fails. */
        execlp(command, command, NULL);
        write_string(COMMAND_NOT_FOUND);
        exit(EXIT_FAILURE);
    }

    /* Parent: waits for the child to finish */
    wait(NULL);
}

int main(void)
{
    char command[MAX_COMMAND_LEN];
    int length;

    write_string(WELCOME_MESSAGE);

    while (1) {
        write_string(PROMPT);

        length = read(STDIN_FILENO, command, MAX_COMMAND_LEN - 1);
        if (length <= 0) {
            /* Ctrl+D: nothing was typed, so the cursor is still after the prompt */
            write_string(NEWLINE);
            break;
        }

        /* Replace the '\n' typed with Enter by the end of string */
        command[length - 1] = '\0';

        if (command[0] == '\0') {
            continue;
        }

        if (strncmp(command, EXIT_COMMAND, MAX_COMMAND_LEN) == 0) {
            break;
        }

        execute_command(command);
    }

    write_string(GOODBYE_MESSAGE);
    return EXIT_SUCCESS;
}
