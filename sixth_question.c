#include <string.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <time.h>

#define INPUT_BUFFER_SIZE 1024
#define PROMPT_BUFFER_SIZE 64

// Auxiliary functions

// Sixth question: argument parsing
#define MAX_ARGS 64
#define ARG_DELIMITERS " "


// Sixth question: parsing function
int parse_arguments(char *line, char *argv[], int max_args)
{
    int argc = 0;
    char *token = strtok(line, ARG_DELIMITERS);

    while (token != NULL && argc < max_args - 1) // keep one slot for NULL
    {
        argv[argc] = token;
        argc++;
        token = strtok(NULL, ARG_DELIMITERS); // NULL: go on with the same line
    }
    argv[argc] = NULL;

    return argc;
}

// Fourth question: we rebuild the prompt with the exit code or the signal number
void build_prompt(char *prompt, size_t size, int status, int time_exec)
{
    if (WIFEXITED(status)) // the program ended normally
    {
        snprintf(prompt, size, "enseash [exit:%d | %dms] %% ", WEXITSTATUS(status), time_exec);
    }
    else if (WIFSIGNALED(status)) // the program was killed by a signal
    {
        snprintf(prompt, size, "enseash [sign:%d | %dms] %% ", WTERMSIG(status), time_exec);
    }
}

void terminal (void){
    // First question: First message the user will see at opening our shell
    write(STDOUT_FILENO, "Bienvenue dans le shell ENSEA.\n", strlen("Bienvenue dans le shell ENSEA.\n"));
    write(STDOUT_FILENO, "Pour quitter, taper 'exit'.\n", strlen("Pour quitter, taper 'exit'.\n"));

    // Fifth question : usefull structs for time computation
    struct timespec start, end;

    // Second question:
    // Usefull variables
    int nb_lus; // Received bytes
    char input_buffer[INPUT_BUFFER_SIZE];

    double time_exec = 0;

    // Fourth question: status of the previous command and prompt built from it
    int status = 0;
    char prompt[PROMPT_BUFFER_SIZE] = "enseash % "; // First prompt: no previous command yet

    while (1)
    {
        // Prompt displayed before each command
        write(STDOUT_FILENO, prompt, strlen(prompt));

        // Reading what's inside of our input_buffer
        nb_lus = read(STDIN_FILENO, input_buffer, sizeof(input_buffer) - 1);

        // Error case
        if (nb_lus == -1)
        {
            perror("read");
            exit(EXIT_FAILURE);
        }

        // Third question: Ctrl+D (nothing to read) -> goodbye message and we go out of the loop
        if (nb_lus == 0)
        {
            write(STDOUT_FILENO, "\nBye bye...\n", strlen("\nBye bye...\n"));
            break;
        }

        // We remove the final '\n' and end the string
        if (input_buffer[nb_lus - 1] == '\n')
        {
            nb_lus--;
        }
        input_buffer[nb_lus] = '\0';

        // If the user command is empty: we go back to the loop starting point
        if (nb_lus == 0)
        {
            continue;
        }

        // Third question: "exit" command -> goodbye message and we go out of the loop
        if (strncmp(input_buffer, "exit", INPUT_BUFFER_SIZE) == 0)
        {
            write(STDOUT_FILENO, "Bye bye...\n", strlen("Bye bye...\n"));
            break;
        }

        // Sixth question: split the command line before creating the child
        char *args[MAX_ARGS];
        if (parse_arguments(input_buffer, args, MAX_ARGS) == 0)
        {
            continue; // the line only contained spaces
        }

        // Process managing
        // Starting counting computation time
        clock_gettime(CLOCK_MONOTONIC, &start);

        pid_t pid = fork();
        if (pid == 0)
        { // child code
            // Command execution
            execvp(args[0], args); // sixth question: program name + its arguments

            // Error case (we only get here if execvp failed)
            perror("execvp");   // Error message
            exit(EXIT_FAILURE); // kill the child process
        }
        else if (pid > 0)
        { // father code
            // waiting for the son to finish
            wait(&status);
            // Finishing counting computation time
            clock_gettime(CLOCK_MONOTONIC, &end);

            // Duration
            time_exec = ((end.tv_sec - start.tv_sec) + (end.tv_nsec - start.tv_nsec) / 1e9) * 1e3;

            //Rebuilding the prompt
            build_prompt(prompt, sizeof(prompt), status, time_exec); 
        }
        else
        { // error in process creation
            perror("fork");
        }
    }
}

// Main function
int main(void){
    terminal();
    return (0);
}
