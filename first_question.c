#include <string.h>
#include <unistd.h>

int main (void){
    //First message the user will see at opening our shell
    write(STDOUT_FILENO, "Bienvenue dans le shell ENSEA.\n", strlen("Bienvenue dans le shell ENSEA.\n"));
    write(STDOUT_FILENO, "Pour quitter, taper 'exit'.\n", strlen("Pour quitter, taper 'exit'.\n"));
    write(STDOUT_FILENO, "enseash %\n", strlen("enseash %\n"));

    return(0);
}