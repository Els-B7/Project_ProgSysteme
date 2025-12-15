// Lancer dans 2 terminales les programmes separrement 
//Toutes les libraires dont l'on aura besoin:
#define _GNU_SOURCE
#include <stdlib.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <semaphore.h>
#include <sys/mman.h> 
#include <fcntl.h> // Nécessaire pour O_CREAT, O_RDWR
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
} info_partagee;

int main(){

    //On utilise shm_open pour créer une zone mémoire nommée (au lieu de MAP_ANONYMOUS du fork)
    int fd = shm_open(SHM_NAME, O_CREAT | O_RDWR, 0644);
    if (fd == -1) { perror("Erreur shm_open"); exit(1); }

    //On définit la taille de la zone mémoire
    if (ftruncate(fd, sizeof(info_partagee)) == -1) { perror("ftruncate"); exit(1); }

    //On utilise une mmap pour avoir une zone mémoire partagée
    info_partagee *mp = mmap(NULL, sizeof(info_partagee), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0); //"mp" pour "memoire partagée"

    if (mp == MAP_FAILED) { //On teste si l'appel à mmap a échoué.
        perror("Erreur lors de l'appel mmap"); 
        exit(1); 
    }
    close(fd); //On peut fermer le descripteur

    //On initialise ensuite les indices à 0
    mp->in=0;
    mp->out=0;

    //On initialise ensuite les sémaphores avec la fonction sem_open (version nommée de sem_init)
    sem_t *s1 = sem_open(SEM_S1_NAME, O_CREAT, 0644, N); //On initialise s1 à N car les 10 emplacement de la file sont vides 
    sem_t *s2 = sem_open(SEM_S2_NAME, O_CREAT, 0644, 0); //On initialise après s2 à 0 car la file est vide au départ (0 place pleine)

    if (s1 == SEM_FAILED || s2 == SEM_FAILED) { perror("Erreur sem_open"); exit(1); }

    srand(time(NULL) ^ getpid()); //Pour l'aléatoire

    //Process producteur
    for(int i=0;i<20;i++){ //On créer 20 nombres à travers une boucle for (le producteur produit 20 entiers)

        int x = rand() % 100; //On se genere ici un entier entre 0 et 99
        sem_wait(s1); //Si s1=0, le producteur dort jusqu'à qu'une place se libere dans la file
        
        mp->messages[mp->in]=x; //On met le nombre x généré à l'indice "mp->in" 
        
        printf("Producteur: J'ai écrit le nombre %d dans l'emplacement %d\n", x, mp->in);

        mp->in=(mp->in + 1) % N; //On incrémente l'indice du tableau d'un 1 sans jamais sortir du tableau
                                 // de taille N, lorsqu'on dépasse le dernier élément, on revient à la premiere position
        sem_post(s2); //On incrémente le compteur de message, et on réveille le consommateur s'il dormait
        
        sleep(1); //On fait dormir le producteur 1 sec par précaution
    }

    return 0;
}