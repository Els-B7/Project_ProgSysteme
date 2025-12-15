#include <unistd.h>   // read, write, STDIN_FILENO
#include <fcntl.h>    // O_WRONLY, O_NONBLOCK
#include <sys/stat.h> // mkfifo
#include <string.h>   // strlen, strcmp

#define PIPE_PROD "/tmp/pipe_prod"
#define PIPE_CONS "/tmp/pipe_cons"

int main() {
    char buffer[128]; 
    int fd;
    int n; 

    // Création des tubes (Slide 74)
    // On ne vérifie pas l'erreur ici pour rester minimaliste (si ça existe déjà, ça continue)
    mkfifo(PIPE_PROD, 0666);
    mkfifo(PIPE_CONS, 0666);

    while (1) {
        // Lecture de l'entrée clavier via l'appel système read (TP Page 27)
        // Bloquant jusqu'à ce qu'on tape quelque chose
        n = read(STDIN_FILENO, buffer, 128);
        
        if (n > 0) {
            // Remplacement du saut de ligne final par \0
            buffer[n-1] = '\0'; 

            // Format attendu : "x message" (minimum 3 caractères)
            if (strlen(buffer) > 2 && buffer[1] == ' ') {
                
                char *message = buffer + 2; 
                char *cible = NULL;

                if (buffer[0] == 'p') cible = PIPE_PROD;
                else if (buffer[0] == 'c') cible = PIPE_CONS;

                if (cible != NULL) {
                    // Ouverture non-bloquante (TP Page 28)
                    fd = open(cible, O_WRONLY | O_NONBLOCK);
                    
                    if (fd != -1) {
                        // Envoi du message + le caractère nul
                        write(fd, message, strlen(message) + 1);
                        close(fd);
                    }
                }
            }
        }
    }
    return 0;
}