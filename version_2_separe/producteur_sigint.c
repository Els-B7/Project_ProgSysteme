// Lancer dans 2 terminales les programmes separrement 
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

#define N 10 //le nombre d'entiers qu'on va utiliser dans le tableau

// Noms pour identifier les ressources (Obligatoire car les processus sont séparés)
#define SHM_NAME "/memoire_partagee_projet"
#define SEM_S1_NAME "/sem_vide_s1" 
#define SEM_S2_NAME "/sem_plein_s2"

//Structure qui va définir l'info partagée
typedef struct {
    int messages[N]; //on se restreint à un tableau de 10 entier 
    int in; //indice ou le producteur va écrire
    int out; //indicé ou le consommateur va lire
    int arret; //nouveau flag pour signaler l'arrêt aux 2 processus
} info_partagee;

// VARIABLES GLOBALES (Pour être accessibles dans la routine)
info_partagee *mp;
sem_t *s1;
sem_t *s2;

// Routine exécutée quand on reçoit SIGINT (Ctrl+C)
void routine_producteur(int code) {
    printf("\nProducteur: SIGINT reçu, je préviens le consommateur et je quitte !\n");
    
    // On met le flag d'arrêt à 1 pour l'autre processus
    if (mp != NULL) mp->arret = 1;

    // IMPORTANT : On débloque les sémaphores pour réveiller le consommateur s'il dort
    if (s2 != NULL) sem_post(s2); 
    if (s1 != NULL) sem_post(s1);

    exit(0); // On termine le processus
}

int main(){
    //Configuration du signal comme dans le cours
    struct sigaction sig;
    sig.sa_handler = routine_producteur;
    sigaction(SIGINT, &sig, NULL);

    //On utilise shm_open pour créer une zone mémoire nommée (au lieu de MAP_ANONYMOUS du fork)
    int fd = shm_open(SHM_NAME, O_CREAT | O_RDWR, 0644);
    if (fd == -1) { perror("Erreur shm_open"); exit(1); }

    //On définit la taille de la zone mémoire
    if (ftruncate(fd, sizeof(info_partagee)) == -1) { perror("ftruncate"); exit(1); }

    //On utilise une mmap pour avoir une zone mémoire partagée
    mp = mmap(NULL, sizeof(info_partagee), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0); //"mp" pour "memoire partagée"

    if (mp == MAP_FAILED) { //On teste si l'appel à mmap a échoué.
        perror("Erreur lors de l'appel mmap"); 
        exit(1); 
    }
    close(fd); //On peut fermer le descripteur

    //On initialise ensuite les indices à 0
    mp->in=0;
    mp->out=0;
    mp->arret = 0; // On initialise l'arrêt à 0

    //On initialise ensuite les sémaphores avec la fonction sem_open (version nommée de sem_init)
    s1 = sem_open(SEM_S1_NAME, O_CREAT, 0644, N); //On initialise s1 à N car les 10 emplacement de la file sont vides 
    s2 = sem_open(SEM_S2_NAME, O_CREAT, 0644, 0); //On initialise après s2 à 0 car la file est vide au départ (0 place pleine)

    if (s1 == SEM_FAILED || s2 == SEM_FAILED) { perror("Erreur sem_open"); exit(1); }

    srand(time(NULL) ^ getpid()); //Pour l'aléatoire

    //Process producteur
    for(int i=0;i<20;i++){ //On créer 20 nombres à travers une boucle for (le producteur produit 20 entiers)

        // Avant d'attendre, on regarde si l'autre a demandé l'arrêt
        if (mp->arret == 1) {
            printf("Producteur: L'autre processus a quitté via Ctrl+C. Je m'arrête.\n");
            break;
        }

        int x = rand() % 100; //On se genere ici un entier entre 0 et 99
        sem_wait(s1); //Si s1=0, le producteur dort jusqu'à qu'une place se libere dans la file
        
        // Après le réveil, on vérifie si on a été réveillé pour quitter
        if (mp->arret == 1) break;

        mp->messages[mp->in]=x; //On met le nombre x généré à l'indice "mp->in" 
        printf("Producteur: J'ai écrit le nombre %d dans l'emplacement %d\n", x, mp->in);

        mp->in=(mp->in + 1) % N; //On incrémente l'indice du tableau d'un 1 sans jamais sortir du tableau
                                 // de taille N, lorsqu'on dépasse le dernier élément, on revient à la premiere position
        sem_post(s2); //On incrémente le compteur de message, et on réveille le consommateur s'il dormait
        
        sleep(1); //On fait dormir le producteur 1 sec par précaution
    }

    // Nettoyage à la fin normale de la boucle
    sem_close(s1);
    sem_close(s2);
    munmap(mp, sizeof(info_partagee));
    // On ne fait pas unlink ici, on laisse le producteur détruire le fichier final
    
    printf("Producteur terminé.\n");
    return 0;
}