// Lancer dans 2 terminales les programmes separrement 
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <semaphore.h>
#include <sys/mman.h>
#include <fcntl.h> // Nécessaire pour O_CREAT, O_RDWR
#include <time.h>

// On définit les constantes directement ici
#define N 10 // le nombre d'entiers qu'on va utiliser dans le tableau

// Noms pour retrouver la mémoire et les sémaphores dans le système (/dev/shm)
#define SHM_NAME "/memoire_partagee_projet"
#define SEM_S1_NAME "/sem_vide_s1" 
#define SEM_S2_NAME "/sem_plein_s2"

// Structure qui va définir l'info partagée
// On garde exactement les mêmes champs que dans la version fork
typedef struct {
    int messages[N]; // on se restreint à un tableau de 10 entiers 
    int in;  // indice ou le producteur va écrire
    int out; // indice ou le consommateur va lire
} info_partagee;

int main(){

    // Etape 1 : Création de la zone mémoire partagée
    // Contrairement au fork où on fait MAP_ANONYMOUS, ici on doit nommer la zone
    // shm_open c'est un peu comme open() mais pour créer un objet mémoire partagée POSIX
    int fd = shm_open(SHM_NAME, O_CREAT | O_RDWR, 0644);
    if (fd == -1) { perror("Erreur shm_open"); exit(1); }

    // Etape 2 : On définit la taille (obligatoire avec shm_open)
    // ftruncate permet de "tailler" la zone à la bonne dimension
    if (ftruncate(fd, sizeof(info_partagee)) == -1) { perror("ftruncate"); exit(1); }

    // Etape 3 : Le mappage (mmap)
    // "mp" pour "memoire partagée", plus facile à retenir
    // On met MAP_SHARED pour que les modifs soient visibles par l'autre processus
    info_partagee *mp = mmap(NULL, sizeof(info_partagee), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);

    if (mp == MAP_FAILED) { // On teste si l'appel à mmap a échoué
        perror("Erreur lors de l'appel mmap"); 
        exit(1); 
    }
    close(fd); // On a plus besoin du descripteur une fois mappé

    // On initialise ensuite les indices à 0 pour commencer à se déplacer depuis le début du tableau
    mp->in = 0;
    mp->out = 0;

    // Etape 4 : Les sémaphores
    // Ici on utilise sem_open au lieu de sem_init car les processus ne sont pas père/fils
    // s1 = places vides (initialisé à N=10)
    sem_t *s1 = sem_open(SEM_S1_NAME, O_CREAT, 0644, N); 
    
    // s2 = places pleines (initialisé à 0 au départ car vide)
    sem_t *s2 = sem_open(SEM_S2_NAME, O_CREAT, 0644, 0); 

    if (s1 == SEM_FAILED || s2 == SEM_FAILED) { perror("Erreur sem_open"); exit(1); }

    srand(time(NULL) ^ getpid()); // Pour avoir des nombres différents à chaque lancement

    // --- DEBUT DE LA PRODUCTION ---
    
    for(int i=0; i<20; i++){ // On créer 20 nombres à travers une boucle for (comme dans le fork)

        int x = rand() % 100; // On se genere ici un entier entre 0 et 99
        
        sem_wait(s1); // Si s1=0, le producteur dort jusqu'à qu'une place se libere dans la file
        
        mp->messages[mp->in] = x; // On met le nombre x généré à l'indice "mp->in" 
        
        printf("Producteur: J'ai écrit le nombre %d dans l'emplacement %d\n", x, mp->in);

        mp->in = (mp->in + 1) % N; // On incrémente l'indice du tableau d'un 1 sans jamais sortir du tableau
                                   // de taille N, lorsqu'on dépasse le dernier élément, on revient à la premiere position
        
        sem_post(s2); // On incrémente le compteur de message, et on réveille le consommateur s'il dormait
        
        sleep(1); // On fait dormir le producteur 1 sec par précaution
    }

    return 0;
}