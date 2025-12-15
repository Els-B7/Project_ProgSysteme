//Toutes les libraires dont l'on aura besoin:
#define _GNU_SOURCE
#include <sys/wait.h>
#include <sys/types.h>
#include <stdio.h>
#include <unistd.h>
#include <signal.h> // pour sigaction, kill...
#include <semaphore.h>
#include <sys/mman.h>
#include <fcntl.h>    // Pour O_NONBLOCK, O_RDONLY
#include <sys/stat.h> // Pour mkfifo
#include <string.h>   // Pour strcmp
#include <stdlib.h>   // Pour atoi (version int)
#include <time.h>

#define N 10 
#define SHM_NAME "/memoire_partagee_projet"
#define SEM_S1_NAME "/sem_vide_s1" 
#define SEM_S2_NAME "/sem_plein_s2"

//Structure qui va définir l'info partagée (copiée du producteur)
typedef struct {
    int messages[N]; 
    int in; 
    int out; 
    int arret; //Le même flag partagé
} info_partagee;

// VARIABLES GLOBALES
info_partagee *mp;
sem_t *s1;
sem_t *s2;

// Routine exécutée quand on reçoit SIGINT (Ctrl+C)
void routine_consommateur(int code) {
    printf("\nConsommateur: SIGINT reçu, je préviens le producteur et je quitte !\n");
    
    if (mp != NULL) mp->arret = 1;

    // On débloque le producteur s'il est bloqué
    if (s1 != NULL) sem_post(s1);
    if (s2 != NULL) sem_post(s2);

    exit(0);
}

int main(){
    // Configuration du signal
    struct sigaction sig;
    sig.sa_handler = routine_consommateur;
    sigaction(SIGINT, &sig, NULL);

    printf("[Consommateur] Tentative de connexion dans 1 seconde...\n");
    sleep(1);

    //On ouvre la zone mémoire existante
    int fd = shm_open(SHM_NAME, O_RDWR, 0644);
    if (fd == -1) { 
        perror("Erreur shm_open (Lance le producteur d'abord !)"); 
        exit(1); 
    }

    //On utilise une mmap pour avoir une zone mémoire partagée
    mp = mmap(NULL, sizeof(info_partagee), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);

    if (mp == MAP_FAILED) { 
        perror("Erreur lors de l'appel mmap"); 
        exit(1); 
    }
    close(fd);

    //On ouvre les sémaphores existants
    s1 = sem_open(SEM_S1_NAME, 0);
    s2 = sem_open(SEM_S2_NAME, 0);

    if (s1 == SEM_FAILED || s2 == SEM_FAILED) { perror("Erreur sem_open"); exit(1); }

    //Process consommateur
    for(int i=0;i<20;i++){ //On refait la meme boucle que dans le producteur pour que le consommateur consomme exactement ce qui a été produit

        // Vérification de l'arrêt
        if (mp->arret == 1) {
            printf("Consommateur: L'autre processus a quitté via Ctrl+C. Je m'arrête.\n");
            break;
        }

        sem_wait(s2); //On décremente cette fois s2. Si s2 vaut 0 alors la file est vide donc le consommateur se bloque car il n'a plus rien à consommer

        // Vérification après le réveil (si on a été réveillé par la routine de l'autre)
        if (mp->arret == 1) {
            printf("Consommateur: Le producteur a arrêté (Ctrl+C détecté après réveil). Je quitte.\n");
            break;
        }

        int y = mp->messages[mp->out]; //On va chercher dans la mmap la valeur que le consommateur va lire à l'indice "out"
        printf("Consommateur: J'ai lu le nombre %d dans l'emplacement %d\n", y, mp->out);

        mp->out=(mp->out +1)%N; //De meme que précedemment on se déplace dans la file et on revient au départ après etre arrivé au bout avec %N

        sem_post(s1); //On incrémente s1 qui correspond au nombre d'emplacements vides
                      //Et on réveille le producteur s'il dormait
    }

    //Ici on a alloué une mémoire partagée avec shm_open/mmap
    //On nettoie les sémaphores et la mémoire partagée comme dans la version fork (mais avec unlink pour les nommés)
    sem_close(s1);
    sem_close(s2);
    sem_unlink(SEM_S1_NAME);
    sem_unlink(SEM_S2_NAME);
    munmap(mp, sizeof(info_partagee));
    shm_unlink(SHM_NAME); //On détruit l'objet mémoire partagée du système

    printf("Consommateur terminé.\n");
    return 0;
}