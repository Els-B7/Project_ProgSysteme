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
    // On effectue un appel système pour créer des fichiers spéciaux FIFO dans le système de fichiers.
    // Contrairement à un fichier classique, les données ne seront pas stockées sur le disque mais dans un tampon mémoire du noyau.
    // 0666 définit les droits d'accès (lecture/écriture pour tout le monde).
    mkfifo(PIPE_PROD, 0666);
    mkfifo(PIPE_CONS, 0666);

    while (1) {
        // Lecture de l'entrée clavier via l'appel système read (TP Page 27)
        // Bloquant jusqu'à ce qu'on tape quelque chose
        // On demande au noyau de lire depuis le descripteur 0 (entrée standard/clavier).
        // Le noyau met ce processus en état "SLEEPING" (bloqué) tant que l'utilisateur n'appuie pas sur Entrée.
        // Une fois l'entrée reçue, les données sont copiées du tampon noyau vers notre buffer utilisateur.
        n = read(STDIN_FILENO, buffer, 128);
        
        if (n > 0) {
            // Remplacement du saut de ligne final par \0
            // On modifie directement la mémoire du buffer.
            // On remplace le caractère '\n' (touche Entrée) par le caractère nul '\0'
            // pour transformer le tableau d'octets en une chaîne de caractères C valide.
            buffer[n-1] = '\0'; 

            // Format attendu : "x message" (minimum 3 caractères)
            // On utilise strlen qui parcourt la mémoire jusqu'au premier '\0' pour compter la taille.
            if (strlen(buffer) > 2 && buffer[1] == ' ') {
                
                // On utilise l'arithmétique des pointeurs.
                // 'message' pointe maintenant vers l'adresse mémoire de buffer + 2 octets.
                // Cela permet d'ignorer le préfixe ("p " ou "c ") sans avoir à copier la chaîne ailleurs en mémoire.
                char *message = buffer + 2; 
                char *cible = NULL;

                if (buffer[0] == 'p') cible = PIPE_PROD;
                else if (buffer[0] == 'c') cible = PIPE_CONS;

                if (cible != NULL) {
                    // Ouverture non-bloquante (TP Page 28)
                    // On demande au noyau un descripteur de fichier pour écrire (O_WRONLY) dans le tube cible.
                    // Le flag O_NONBLOCK est crucial ici : 
                    // - Sans lui, 'open' bloquerait si aucun processus n'est en train de lire le tube de l'autre côté.
                    // - Avec lui, si personne n'écoute, 'open' retourne immédiatement -1 (erreur) au lieu de bloquer l'interface.
                    fd = open(cible, O_WRONLY | O_NONBLOCK);
                    
                    if (fd != -1) {
                        // Envoi du message + le caractère nul
                        // On effectue un appel système pour copier les données de la mémoire utilisateur vers le tampon noyau du tube.
                        // Le '+1' sert à envoyer le '\0' final pour que le destinataire reçoive une chaîne bien formée.
                        // Si le processus destinataire était bloqué sur un 'read', le noyau le réveille (état READY).
                        write(fd, message, strlen(message) + 1);
                        
                        // On libère le descripteur de fichier.
                        // Cela décrémente le compteur de références du fichier ouvert dans le noyau.
                        close(fd);
                    }
                }
            }
        }
    }
    return 0;
}