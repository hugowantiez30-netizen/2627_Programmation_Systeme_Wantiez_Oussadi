#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <sys/wait.h>

#define MAX_MSG_SIZE 256
#define MAX_CMD_SIZE 128

#define WELCOME_MSG "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT "enseash % "
#define EXEC_ERROR_MSG "Command not found\n"
#define EXIT_CMD "exit"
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

// Run a simple command (without arguments) in a child process
// and wait for it to finish
void execute_command(const char *command)
{
    pid_t pid = fork();

    if (pid == 0) {
        // Child: replace the process image by the requested program
        execlp(command, command, (char *)NULL);

        // execlp only returns if the command could not be executed
        display(EXEC_ERROR_MSG);
        exit(EXIT_FAILURE);
    }

    // Parent: wait for the child to end before showing the prompt again
    int status;
    wait(&status);
}

int main(void)
{
    char command[MAX_CMD_SIZE];

    display(WELCOME_MSG);

    // REPL: read a command, execute it, then show the prompt again
    while (1) {
        display(PROMPT);

        // <ctrl>+d (end of input): go to a new line, since the cursor is still after the prompt
        if (read_command(command) <= 0) {
            display(NEW_LINE);
            break;
        }

        // Empty line: just show the prompt again
        if (command[0] == '\0') {
            continue;
        }

        if (strncmp(command, EXIT_CMD, MAX_CMD_SIZE) == 0) {
            break;
        }

        execute_command(command);
    }

    display(BYE_MSG);
    return EXIT_SUCCESS;
}
