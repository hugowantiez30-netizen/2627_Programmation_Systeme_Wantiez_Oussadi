#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <time.h>
#include <sys/wait.h>

#define MAX_MSG_SIZE 256
#define MAX_CMD_SIZE 128
#define MAX_PROMPT_SIZE 64
#define MAX_ARGS 16

#define NS_PER_MS 1000000
#define MS_PER_S 1000

#define WELCOME_MSG "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT "enseash % "
#define PROMPT_EXIT_FORMAT "enseash [exit:%d|%ldms] %% "
#define PROMPT_SIGNAL_FORMAT "enseash [sign:%d|%ldms] %% "
#define EXEC_ERROR_MSG "Command not found\n"
#define EXIT_CMD "exit"
#define ARG_SEPARATORS " \t"
#define BYE_MSG "Bye bye...\n"
#define NEW_LINE "\n"

// Write a message on the standard output
void display(const char *msg)
{
    write(STDOUT_FILENO, msg, strnlen(msg, MAX_MSG_SIZE));
}

// Read the user command from the standard input and remove the final '\n'.
// Returns the number of bytes read, or a value <= 0 on end of input or error.
ssize_t read_command(char *command)
{
    ssize_t nb_read = read(STDIN_FILENO, command, MAX_CMD_SIZE - 1);

    if (nb_read > 0) {
        command[nb_read] = '\0';
        if (command[nb_read - 1] == '\n') {
            command[nb_read - 1] = '\0';
        }
    }
    return nb_read;
}

// Split the command line into words (program name then its arguments).
// argv is filled with pointers into command and ends with NULL, as execvp expects.
void parse_command(char *command, char *argv[])
{
    int argc = 0;
    char *word = strtok(command, ARG_SEPARATORS);

    // Keep the last slot of argv for the final NULL
    while (word != NULL && argc < MAX_ARGS - 1) {
        argv[argc] = word;
        argc++;
        word = strtok(NULL, ARG_SEPARATORS);
    }
    argv[argc] = NULL;
}

// Return the time elapsed between start and end, in milliseconds
long elapsed_ms(struct timespec start, struct timespec end)
{
    return (end.tv_sec - start.tv_sec) * MS_PER_S
           + (end.tv_nsec - start.tv_nsec) / NS_PER_MS;
}

// Run a command (with its arguments) in a child process,
// wait for it to finish and return its status (as filled by wait).
// The execution time is stored in *duration_ms.
int execute_command(char *argv[], long *duration_ms)
{
    struct timespec start, end;

    // Start the timer just before creating the child
    clock_gettime(CLOCK_MONOTONIC, &start);

    pid_t pid = fork();

    if (pid == 0) {
        // Child: replace the process image by the requested program
        execvp(argv[0], argv);

        // execvp only returns if the command could not be executed
        display(EXEC_ERROR_MSG);
        exit(EXIT_FAILURE);
    }

    // Parent: wait for the child to end before showing the prompt again
    int status;
    wait(&status);

    // Stop the timer once the command is over
    clock_gettime(CLOCK_MONOTONIC, &end);
    *duration_ms = elapsed_ms(start, end);

    return status;
}

// Build the prompt showing how the previous command ended:
// its exit code if it returned normally, or the signal that killed it,
// followed by its execution time
void build_prompt(char *prompt, int status, long duration_ms)
{
    if (WIFEXITED(status)) {
        snprintf(prompt, MAX_PROMPT_SIZE, PROMPT_EXIT_FORMAT, WEXITSTATUS(status), duration_ms);
    } else if (WIFSIGNALED(status)) {
        snprintf(prompt, MAX_PROMPT_SIZE, PROMPT_SIGNAL_FORMAT, WTERMSIG(status), duration_ms);
    }
}

int main(void)
{
    char command[MAX_CMD_SIZE];
    char prompt[MAX_PROMPT_SIZE];
    char *argv[MAX_ARGS];

    display(WELCOME_MSG);

    // No command has been run yet: start with the simple prompt
    strncpy(prompt, PROMPT, MAX_PROMPT_SIZE);

    // REPL: read a command, execute it, then show the prompt again
    while (1) {
        display(prompt);

        // <ctrl>+d (end of input): go to a new line, since the cursor is still after the prompt
        if (read_command(command) <= 0) {
            display(NEW_LINE);
            break;
        }

        parse_command(command, argv);

        // Empty line (or only spaces): just show the prompt again
        if (argv[0] == NULL) {
            continue;
        }

        if (strncmp(argv[0], EXIT_CMD, MAX_CMD_SIZE) == 0) {
            break;
        }

        long duration_ms;
        int status = execute_command(argv, &duration_ms);
        build_prompt(prompt, status, duration_ms);
    }

    display(BYE_MSG);
    return EXIT_SUCCESS;
}
