#include <unistd.h>
#include <string.h>

#define MAX_MSG_SIZE 256

#define WELCOME_MSG "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT "enseash % "

// Write a message on the standard output
void display(const char *msg)
{
    write(STDOUT_FILENO, msg, strnlen(msg, MAX_MSG_SIZE));
}

int main(void)
{
    display(WELCOME_MSG);
    display(PROMPT);

    return 0;
}
