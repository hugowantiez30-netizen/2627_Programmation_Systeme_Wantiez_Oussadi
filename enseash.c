#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <time.h>
#include <fcntl.h>
#include <sys/wait.h>

#define MAX_MSG_SIZE 256
#define MAX_CMD_SIZE 128
#define MAX_PROMPT_SIZE 64
#define MAX_ARGS 16

#define NS_PER_MS 1000000
#define MS_PER_S 1000
#define OUTPUT_FILE_MODE 0644

#define WELCOME_MSG "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT "enseash % "
#define PROMPT_EXIT_FORMAT "enseash [exit:%d|%ldms] %% "
#define PROMPT_SIGNAL_FORMAT "enseash [sign:%d|%ldms] %% "
#define EXEC_ERROR_MSG "Command not found\n"
#define FORK_ERROR_MSG "Error: fork failed\n"
#define WAIT_ERROR_MSG "Error: wait failed\n"
#define CLOCK_ERROR_MSG "Error: clock_gettime failed\n"
#define SYNTAX_ERROR_MSG "Syntax error: missing file name after redirection\n"
#define REDIRECT_ERROR_MSG "Error: cannot redirect to or from the requested file\n"
#define EXIT_CMD "exit"
#define ARG_SEPARATORS " \t"
#define INPUT_REDIRECT "<"
#define OUTPUT_REDIRECT ">"
#define BYE_MSG "Bye bye...\n"
#define NEW_LINE "\n"

// Returned by execute_command when the command could not be run or waited for
#define EXEC_FAILED -1

// Write a message on the standard output, stop the program if write fails
void display(const char *msg)
{
    if (write(STDOUT_FILENO, msg, strnlen(msg, MAX_MSG_SIZE)) == -1) {
        exit(EXIT_FAILURE);
    }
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

// Tell whether a word is exactly the given token
int is_token(const char *word, const char *token)
{
    return strncmp(word, token, MAX_CMD_SIZE) == 0;
}

// Look for "< file" and "> file" in argv. The file names are returned in
// *input_file and *output_file (NULL if absent) and the redirection words
// are removed from argv, so that argv only holds the program and its arguments.
// Returns 0 on success, -1 if a file name is missing.
int extract_redirections(char *argv[], char **input_file, char **output_file)
{
    int kept = 0;

    *input_file = NULL;
    *output_file = NULL;

    for (int i = 0; argv[i] != NULL; i++) {
        if (is_token(argv[i], INPUT_REDIRECT) || is_token(argv[i], OUTPUT_REDIRECT)) {
            char **target = is_token(argv[i], INPUT_REDIRECT) ? input_file : output_file;

            // The word after the symbol is the file name
            i++;
            if (argv[i] == NULL) {
                return -1;
            }
            *target = argv[i];
        } else {
            argv[kept] = argv[i];
            kept++;
        }
    }
    argv[kept] = NULL;
    return 0;
}

// Open a file and make it replace the given standard descriptor (stdin or stdout).
// Used in the child only, so the shell itself keeps its normal input and output.
// Returns 0 on success, -1 on error.
int redirect_to_file(const char *file, int flags, int std_fd)
{
    int fd = open(file, flags, OUTPUT_FILE_MODE);

    if (fd == -1) {
        return -1;
    }
    if (dup2(fd, std_fd) == -1) {
        close(fd);
        return -1;
    }
    // The descriptor is duplicated on std_fd: the original is not needed anymore
    if (close(fd) == -1) {
        return -1;
    }
    return 0;
}

// Return the time elapsed between start and end, in milliseconds
long elapsed_ms(struct timespec start, struct timespec end)
{
    return (end.tv_sec - start.tv_sec) * MS_PER_S
           + (end.tv_nsec - start.tv_nsec) / NS_PER_MS;
}

// Run a command (with its arguments) in a child process, with optional
// redirection of its input and output to files, wait for it to finish
// and return its status (as filled by wait), or EXEC_FAILED on error.
// The execution time is stored in *duration_ms.
int execute_command(char *argv[], const char *input_file, const char *output_file,
                    long *duration_ms)
{
    struct timespec start, end;
    int status;

    // Start the timer just before creating the child
    if (clock_gettime(CLOCK_MONOTONIC, &start) == -1) {
        display(CLOCK_ERROR_MSG);
        return EXEC_FAILED;
    }

    pid_t pid = fork();

    if (pid == -1) {
        display(FORK_ERROR_MSG);
        return EXEC_FAILED;
    }

    if (pid == 0) {
        // Child: plug stdin / stdout on the requested files before the exec
        if (input_file != NULL
            && redirect_to_file(input_file, O_RDONLY, STDIN_FILENO) == -1) {
            display(REDIRECT_ERROR_MSG);
            _exit(EXIT_FAILURE);
        }
        if (output_file != NULL
            && redirect_to_file(output_file, O_WRONLY | O_CREAT | O_TRUNC, STDOUT_FILENO) == -1) {
            display(REDIRECT_ERROR_MSG);
            _exit(EXIT_FAILURE);
        }

        // Replace the process image by the requested program
        execvp(argv[0], argv);

        // execvp only returns if the command could not be executed
        display(EXEC_ERROR_MSG);
        _exit(EXIT_FAILURE);
    }

    // Parent: wait for the child to end before showing the prompt again
    if (wait(&status) == -1) {
        display(WAIT_ERROR_MSG);
        return EXEC_FAILED;
    }

    // Stop the timer once the command is over
    if (clock_gettime(CLOCK_MONOTONIC, &end) == -1) {
        display(CLOCK_ERROR_MSG);
        return EXEC_FAILED;
    }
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
    char *input_file;
    char *output_file;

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

        if (extract_redirections(argv, &input_file, &output_file) == -1) {
            display(SYNTAX_ERROR_MSG);
            continue;
        }

        // Empty line (or only spaces): just show the prompt again
        if (argv[0] == NULL) {
            continue;
        }

        if (strncmp(argv[0], EXIT_CMD, MAX_CMD_SIZE) == 0) {
            break;
        }

        long duration_ms;
        int status = execute_command(argv, input_file, output_file, &duration_ms);
        if (status == EXEC_FAILED) {
            // Nothing reliable to display: fall back to the simple prompt
            strncpy(prompt, PROMPT, MAX_PROMPT_SIZE);
        } else {
            build_prompt(prompt, status, duration_ms);
        }
    }

    display(BYE_MSG);
    return EXIT_SUCCESS;
}