#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/wait.h>

#define WELCOME_MESSAGE     "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define GOODBYE_MESSAGE     "Bye bye...\n"
#define PROMPT              "enseash % "
#define PROMPT_START        "enseash ["
#define PROMPT_EXIT         "exit:"
#define PROMPT_SIGNAL       "sign:"
#define PROMPT_SEPARATOR    "|"
#define PROMPT_END          "ms] % "
#define EXIT_COMMAND        "exit"
#define ARG_SEPARATORS      " \t"
#define NEWLINE             "\n"
#define FORK_ERROR          "Error: fork failed\n"
#define WAIT_ERROR          "Error: wait failed\n"
#define READ_ERROR          "Error: read failed\n"
#define CLOCK_ERROR         "Error: clock_gettime failed\n"
#define TOO_MANY_ARGS_ERROR "Error: too many arguments\n"
#define COMMAND_NOT_FOUND   "Command not found\n"
#define OPEN_ERROR          "Error: cannot open file\n"
#define DUP2_ERROR          "Error: dup2 failed\n"
#define CLOSE_ERROR         "Error: close failed\n"
#define NO_FILE_ERROR       "Error: missing file name after < or >\n"
#define NO_COMMAND_ERROR    "Error: missing command before < or >\n"
#define INPUT_REDIRECTION   "<"
#define OUTPUT_REDIRECTION  ">"
#define INPUT_FLAGS         O_RDONLY
#define OUTPUT_FLAGS        (O_WRONLY | O_CREAT | O_TRUNC)
#define FILE_PERMISSIONS    0644
#define NEWLINE_CHAR        '\n'
#define END_OF_STRING       '\0'
#define DIGIT_ZERO          '0'
#define DECIMAL_BASE        10
#define MS_PER_SECOND       1000
#define NS_PER_MS           1000000
#define MAX_MESSAGE_LEN     256
#define MAX_COMMAND_LEN     128
#define MAX_ARGS            32
#define ERROR_REDIRECTION   1
#define ERROR_WRITE_FAILED  126
#define ERROR_EXEC_FAILED   127
#define SYSCALL_ERROR       -1
#define CHILD_PID           0
#define END_OF_INPUT        0
#define READ_OK             0
#define READ_STOP           -1
#define KEEP_RUNNING        1
#define STRINGS_EQUAL       0
#define NO_STATUS           -1
#define NO_TIME             0
#define NOTHING_TO_RUN      0
#define REDIRECT_OK         0
#define REDIRECT_FAILED     -1
#define NO_REDIRECTION      -1

/* Writes message on fd (STDOUT_FILENO or STDERR_FILENO). Stops if write fails. */
void write_string(int fd, char *message)
{
    int length = strnlen(message, MAX_MESSAGE_LEN);

    if (write(fd, message, length) == SYSCALL_ERROR) {
        _exit(ERROR_WRITE_FAILED);
    }
}

/* Writes a positive number: first all digits but the last one, then the last one */
void write_number(int number)
{
    char digit[] = "0";

    if (number >= DECIMAL_BASE) {
        write_number(number / DECIMAL_BASE);
    }
    digit[0] = DIGIT_ZERO + number % DECIMAL_BASE;
    write_string(STDOUT_FILENO, digit);
}

/* Shows "enseash % ", or the exit code / signal and duration of the last command */
void display_prompt(int status, int duration_ms)
{
    if (status == NO_STATUS) {
        write_string(STDOUT_FILENO, PROMPT);
        return;
    }

    write_string(STDOUT_FILENO, PROMPT_START);
    if (WIFEXITED(status)) {
        write_string(STDOUT_FILENO, PROMPT_EXIT);
        write_number(WEXITSTATUS(status));
    } else {
        /* Not a normal exit: the command was killed by a signal */
        write_string(STDOUT_FILENO, PROMPT_SIGNAL);
        write_number(WTERMSIG(status));
    }
    write_string(STDOUT_FILENO, PROMPT_SEPARATOR);
    write_number(duration_ms);
    write_string(STDOUT_FILENO, PROMPT_END);
}

/* Stores the current time in now (zero if clock_gettime fails) */
void get_time(struct timespec *now)
{
    /* CLOCK_MONOTONIC never goes backwards, unlike the clock of the system */
    if (clock_gettime(CLOCK_MONOTONIC, now) == SYSCALL_ERROR) {
        write_string(STDERR_FILENO, CLOCK_ERROR);
        now->tv_sec = NO_TIME;
        now->tv_nsec = NO_TIME;
    }
}

/* Reads one line into command. Returns READ_OK, or READ_STOP on Ctrl+D or error. */
int read_command(char *command)
{
    ssize_t length = read(STDIN_FILENO, command, MAX_COMMAND_LEN - 1);

    if (length == SYSCALL_ERROR) {
        write_string(STDERR_FILENO, READ_ERROR);
        return READ_STOP;
    }
    if (length == END_OF_INPUT) {
        /* Ctrl+D prints no newline: add one before "Bye bye..." */
        write_string(STDOUT_FILENO, NEWLINE);
        return READ_STOP;
    }

    /* Remove the '\n' of the Enter key, if there is one */
    if (command[length - 1] == NEWLINE_CHAR) {
        length = length - 1;
    }
    command[length] = END_OF_STRING;
    return READ_OK;
}

/* Cuts command into words put in args, followed by NULL.
   Returns the number of words, or NOTHING_TO_RUN if there are too many. */
int split_command(char *command, char **args)
{
    int count = 0;
    char *word = strtok(command, ARG_SEPARATORS);

    while (word != NULL) {
        /* The last slot is kept for the NULL that execvp needs */
        if (count == MAX_ARGS - 1) {
            write_string(STDERR_FILENO, TOO_MANY_ARGS_ERROR);
            return NOTHING_TO_RUN;
        }
        args[count] = word;
        count = count + 1;
        word = strtok(NULL, ARG_SEPARATORS);
    }

    args[count] = NULL;
    return count;
}

/* Opens file_name and uses it in place of stream (STDIN_FILENO or STDOUT_FILENO).
   Returns REDIRECT_OK or REDIRECT_FAILED. */
int redirect_to_file(char *file_name, int stream, int open_flags)
{
    int file;

    if (file_name == NULL) {
        write_string(STDERR_FILENO, NO_FILE_ERROR);
        return REDIRECT_FAILED;
    }

    /* The permissions are only used when ">" creates a new file */
    file = open(file_name, open_flags, FILE_PERMISSIONS);
    if (file == SYSCALL_ERROR) {
        write_string(STDERR_FILENO, OPEN_ERROR);
        return REDIRECT_FAILED;
    }
    /* From now on, reading stdin or writing stdout uses the file */
    if (dup2(file, stream) == SYSCALL_ERROR) {
        write_string(STDERR_FILENO, DUP2_ERROR);
        return REDIRECT_FAILED;
    }
    /* stream now points to the file: this copy is not needed anymore */
    if (close(file) == SYSCALL_ERROR) {
        write_string(STDERR_FILENO, CLOSE_ERROR);
        return REDIRECT_FAILED;
    }
    return REDIRECT_OK;
}

/* Applies every "< file" and "> file" found in args, then removes them from args
   so that only the command and its arguments are left for execvp.
   Returns REDIRECT_OK or REDIRECT_FAILED. */
int apply_redirections(char **args)
{
    int i = 0;
    int first_redirection = NO_REDIRECTION;
    int result;

    while (args[i] != NULL) {
        if (strncmp(args[i], INPUT_REDIRECTION, MAX_COMMAND_LEN) == STRINGS_EQUAL) {
            result = redirect_to_file(args[i + 1], STDIN_FILENO, INPUT_FLAGS);
        } else if (strncmp(args[i], OUTPUT_REDIRECTION, MAX_COMMAND_LEN) == STRINGS_EQUAL) {
            result = redirect_to_file(args[i + 1], STDOUT_FILENO, OUTPUT_FLAGS);
        } else {
            /* A normal word: go to the next one */
            i = i + 1;
            continue;
        }

        if (result == REDIRECT_FAILED) {
            return REDIRECT_FAILED;
        }
        if (first_redirection == NO_REDIRECTION) {
            first_redirection = i;
        }
        /* Skip the symbol and its file name */
        i = i + 2;
    }

    /* The command ends just before the first "<" or ">" */
    if (first_redirection != NO_REDIRECTION) {
        args[first_redirection] = NULL;
    }
    if (args[0] == NULL) {
        write_string(STDERR_FILENO, NO_COMMAND_ERROR);
        return REDIRECT_FAILED;
    }
    return REDIRECT_OK;
}

/* Runs args[0] with its arguments. Returns its status, or NO_STATUS if it could not run. */
int execute_command(char **args)
{
    int status;
    pid_t pid = fork();

    if (pid == SYSCALL_ERROR) {
        write_string(STDERR_FILENO, FORK_ERROR);
        return NO_STATUS;
    }

    if (pid == CHILD_PID) {
        /* Child: sets up its files, then becomes the command.
           The redirections only change the child, never the shell. */
        if (apply_redirections(args) == REDIRECT_FAILED) {
            exit(ERROR_REDIRECTION);
        }
        /* execvp only returns if it fails */
        execvp(args[0], args);
        write_string(STDERR_FILENO, COMMAND_NOT_FOUND);
        exit(ERROR_EXEC_FAILED);
    }

    /* Parent: waits for the child and gets its status */
    if (wait(&status) == SYSCALL_ERROR) {
        write_string(STDERR_FILENO, WAIT_ERROR);
        return NO_STATUS;
    }
    return status;
}

int main(void)
{
    char command[MAX_COMMAND_LEN];
    char *args[MAX_ARGS];
    int status = NO_STATUS;
    int duration_ms = NO_TIME;
    struct timespec start;
    struct timespec end;

    write_string(STDOUT_FILENO, WELCOME_MESSAGE);

    while (KEEP_RUNNING) {
        display_prompt(status, duration_ms);

        if (read_command(command) == READ_STOP) {
            break;
        }
        /* Empty line, only spaces, or too many words: nothing to run */
        if (split_command(command, args) == NOTHING_TO_RUN) {
            continue;
        }
        if (strncmp(args[0], EXIT_COMMAND, MAX_COMMAND_LEN) == STRINGS_EQUAL) {
            break;
        }

        get_time(&start);
        status = execute_command(args);
        get_time(&end);
        duration_ms = (end.tv_sec - start.tv_sec) * MS_PER_SECOND
                    + (end.tv_nsec - start.tv_nsec) / NS_PER_MS;
    }

    write_string(STDOUT_FILENO, GOODBYE_MESSAGE);
    return EXIT_SUCCESS;
}
