#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/wait.h>

#define WELCOME_MESSAGE     "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT              "enseash % "
#define PROMPT_START        "enseash ["
#define PROMPT_EXIT         "exit:"
#define PROMPT_SIGNAL       "sign:"
#define PROMPT_SEPARATOR    "|"
#define PROMPT_TIME_UNIT    "ms"
#define PROMPT_END          "] % "
#define FORK_ERROR          "Error: fork failed\n"
#define WAIT_ERROR          "Error: wait failed\n"
#define CLOCK_ERROR         "Error: clock_gettime failed\n"
#define TOO_MANY_ARGS_ERROR "Error: too many arguments\n"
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
#define MS_PER_SECOND       1000
#define NS_PER_MS           1000000
#define NO_TIME             0
#define MAX_ARGS            32
#define ARG_SEPARATORS      " \t"
#define TOO_MANY_ARGS       -1
#define NO_ARGS             0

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

/* Shows "enseash % " first, then the exit code or signal and the duration of the last command */
void display_prompt(int status, int duration_ms)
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
    write_string(PROMPT_SEPARATOR);
    write_number(duration_ms);
    write_string(PROMPT_TIME_UNIT);
    write_string(PROMPT_END);
}

/* Stores the current time in now. On failure, stores zero. */
void get_time(struct timespec *now)
{
    /* CLOCK_MONOTONIC never jumps backwards, unlike the wall clock */
    if (clock_gettime(CLOCK_MONOTONIC, now) == SYSCALL_ERROR) {
        write_error(CLOCK_ERROR);
        now->tv_sec = NO_TIME;
        now->tv_nsec = NO_TIME;
    }
}

/* Returns the time between start and end, in milliseconds */
int elapsed_ms(struct timespec start, struct timespec end)
{
    int seconds_part = (end.tv_sec - start.tv_sec) * MS_PER_SECOND;
    int nanoseconds_part = (end.tv_nsec - start.tv_nsec) / NS_PER_MS;

    return seconds_part + nanoseconds_part;
}

/* Runs the command args[0] with its arguments. Returns its status, or NO_STATUS if it could not run. */
int execute_command(char **args)
{
    int status;
    pid_t pid = fork();

    if (pid == SYSCALL_ERROR) {
        write_error(FORK_ERROR);
        return NO_STATUS;
    }

    if (pid == CHILD_PID) {
        /* Child: becomes the command. Only returns if the command fails. */
        execvp(args[0], args);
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

/* Splits command into words stored in args, ended by NULL.
   Returns the number of words, or TOO_MANY_ARGS. */
int split_command(char *command, char **args)
{
    int count = 0;
    /* strtok cuts the string in place: each separator becomes '\0' */
    char *word = strtok(command, ARG_SEPARATORS);

    while (word != NULL) {
        /* Keep the last slot for NULL, which execvp needs at the end */
        if (count == MAX_ARGS - 1) {
            write_error(TOO_MANY_ARGS_ERROR);
            return TOO_MANY_ARGS;
        }
        args[count] = word;
        count = count + 1;
        word = strtok(NULL, ARG_SEPARATORS);
    }

    args[count] = NULL;
    return count;
}

int main(void)
{
    char command[MAX_COMMAND_LEN];
    char *args[MAX_ARGS];
    int arg_count;
    int last_status = NO_STATUS;
    int last_duration_ms = NO_TIME;
    struct timespec start;
    struct timespec end;

    write_string(WELCOME_MESSAGE);

    while (KEEP_RUNNING) {
        display_prompt(last_status, last_duration_ms);

        if (read_command(command) == READ_STOP) {
            break;
        }

        arg_count = split_command(command, args);
        /* Empty line, only spaces, or too many words: nothing to run */
        if (arg_count == NO_ARGS || arg_count == TOO_MANY_ARGS) {
            continue;
        }

        if (strncmp(args[0], EXIT_COMMAND, MAX_COMMAND_LEN) == STRINGS_EQUAL) {
            break;
        }

        get_time(&start);
        last_status = execute_command(args);
        get_time(&end);
        last_duration_ms = elapsed_ms(start, end);
    }

    write_string(GOODBYE_MESSAGE);
    return EXIT_SUCCESS;
}
