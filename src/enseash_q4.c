#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

#define WELCOME_MESSAGE     "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT              "enseash % "
#define PROMPT_START        "enseash ["
#define PROMPT_EXIT         "exit:"
#define PROMPT_SIGNAL       "sign:"
#define PROMPT_END          "] % "
#define FORK_ERROR          "Error: fork failed\n"
#define WAIT_ERROR          "Error: wait failed\n"
#define READ_ERROR          "Error: read failed\n"
#define COMMAND_NOT_FOUND   "Command not found\n"
#define GOODBYE_MESSAGE     "Bye bye...\n"
#define NEWLINE             "\n"
#define NEWLINE_CHAR        '\n'
#define END_OF_STRING       '\0'
#define EXIT_COMMAND        "exit"
#define MAX_MESSAGE_LEN     256
#define MAX_COMMAND_LEN     128
#define ERROR_EXEC_FAILED   127
#define ERROR_WRITE_FAILED  126
#define SYSCALL_ERROR       -1
#define CHILD_PID           0
#define END_OF_INPUT        0
#define READ_OK             0
#define READ_STOP           -1
#define KEEP_RUNNING        1
#define STRINGS_EQUAL       0
#define NO_STATUS           -1
#define MAX_DIGITS          12
#define DECIMAL_BASE        10
#define DIGIT_ZERO          '0'
#define NO_MORE_DIGITS      0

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

void write_error(char *message)
{
    write_message(STDERR_FILENO, message);
}

/* Writes a non-negative number in decimal, digit by digit */
void write_number(int number)
{
    char digits[MAX_DIGITS];
    int index = MAX_DIGITS - 1;

    /* Fill the buffer from the end, last digit first */
    digits[index] = END_OF_STRING;
    do {
        index = index - 1;
        digits[index] = DIGIT_ZERO + number % DECIMAL_BASE;
        number = number / DECIMAL_BASE;
    } while (number != NO_MORE_DIGITS);

    write_string(&digits[index]);
}

/* Shows "enseash % " first, then the exit code or signal of the last command */
void display_prompt(int status)
{
    if (status == NO_STATUS) {
        write_string(PROMPT);
        return;
    }

    write_string(PROMPT_START);
    if (WIFEXITED(status)) {
        write_string(PROMPT_EXIT);
        write_number(WEXITSTATUS(status));
    } else if (WIFSIGNALED(status)) {
        write_string(PROMPT_SIGNAL);
        write_number(WTERMSIG(status));
    }
    write_string(PROMPT_END);
}

/* Runs the command and returns its status, or NO_STATUS if it could not run */
int execute_command(char *command)
{
    int status;
    pid_t pid = fork();

    if (pid == SYSCALL_ERROR) {
        write_error(FORK_ERROR);
        return NO_STATUS;
    }

    if (pid == CHILD_PID) {
        /* Child: becomes the command. Only returns if the command fails. */
        execlp(command, command, NULL);
        write_error(COMMAND_NOT_FOUND);
        exit(ERROR_EXEC_FAILED);
    }

    /* Parent: waits for the child to finish */
    if (wait(&status) == SYSCALL_ERROR) {
        write_error(WAIT_ERROR);
        return NO_STATUS;
    }
    return status;
}

/* Reads one line into command. Returns READ_OK, or READ_STOP on Ctrl+D or read error. */
int read_command(char *command)
{
    ssize_t length = read(STDIN_FILENO, command, MAX_COMMAND_LEN - 1);

    if (length == SYSCALL_ERROR) {
        write_error(READ_ERROR);
        return READ_STOP;
    }

    if (length == END_OF_INPUT) {
        /* Ctrl+D: nothing was typed, so the cursor is still after the prompt */
        write_string(NEWLINE);
        return READ_STOP;
    }

    /* Replace the '\n' typed with Enter by the end of string */
    if (command[length - 1] == NEWLINE_CHAR) {
        length = length - 1;
    }
    command[length] = END_OF_STRING;
    return READ_OK;
}

int main(void)
{
    char command[MAX_COMMAND_LEN];
    int last_status = NO_STATUS;

    write_string(WELCOME_MESSAGE);

    while (KEEP_RUNNING) {
        display_prompt(last_status);

        if (read_command(command) == READ_STOP) {
            break;
        }

        if (command[0] == END_OF_STRING) {
            continue;
        }

        if (strncmp(command, EXIT_COMMAND, MAX_COMMAND_LEN) == STRINGS_EQUAL) {
            break;
        }

        last_status = execute_command(command);
    }

    write_string(GOODBYE_MESSAGE);
    return EXIT_SUCCESS;
}
