#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <semaphore.h>
#include <sys/mman.h>
#include <fcntl.h>

#define N 10 
#define SHM_NAME "/memoire_partagee_projet"
#define SEM_S1_NAME "/sem_vide_s1" 
#define SEM_S2_NAME "/sem_plein_s2"

// On remet la structure pour que le compilo connaisse la taille
typedef struct {
    int messages[N]; 
    int in; 
    int out; 
} info_partagee;

int main(){

    // Petit délai pour être sûr que le producteur a eu le temps de créer la shm
    printf("[Consommateur] Tentative de connexion dans 1 seconde...\n");
    sleep(1); 

    // Etape 1 : Ouverture de la zone (pas de O_CREAT ici, elle existe déjà)
    int fd = shm_open(SHM_NAME, O_RDWR, 0644);
    if (fd == -1) { 
        perror("Erreur shm_open (Lance le producteur d'abord !)"); 
        exit(1); 
    }

    // Etape 2 : Mappage en mémoire
    // On récupère exactement la même zone que le producteur
    info_partagee *mp = mmap(NULL, sizeof(info_partagee), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);

    if (mp == MAP_FAILED) { perror("Erreur mmap"); exit(1); }
    close(fd);

    // Etape 3 : Récupération des sémaphores
    // On met 0 comme valeur car ils sont déjà initialisés par le producteur
    sem_t *s1 = sem_open(SEM_S1_NAME, 0);
    sem_t *s2 = sem_open(SEM_S2_NAME, 0);

    if (s1 == SEM_FAILED || s2 == SEM_FAILED) { perror("Erreur sem_open"); exit(1); }

    // --- DEBUT DE LA CONSOMMATION ---

    for(int i=0; i<20; i++){ // On refait la meme boucle que dans le producteur pour consommer exactement ce qui a été produit

        sem_wait(s2); // On décremente cette fois s2. Si s2 vaut 0 alors la file est vide donc le consommateur se bloque

        int y = mp->messages[mp->out]; // On va chercher dans la mmap la valeur à l'indice "out"

        printf("Consommateur: J'ai lu le nombre %d dans l'emplacement %d\n", y, mp->out);

        mp->out = (mp->out + 1) % N; // De meme que précedemment on se déplace dans la file avec le modulo %N

        sem_post(s1); // On incrémente s1 (emplacements vides) et on réveille le producteur
    }
    
    // On ferme les sémaphores
    sem_close(s1);
    sem_close(s2);

    // On supprime les noms du système (sem_unlink), équivalent du sem_destroy mais pour les nommés
    sem_unlink(SEM_S1_NAME);
    sem_unlink(SEM_S2_NAME);
    
    // On libère la mémoire (munmap)
    munmap(mp, sizeof(info_partagee));
    
    // On supprime l'objet mémoire partagée (shm_unlink), c'est le ménage final
    shm_unlink(SHM_NAME);

    return 0;
}