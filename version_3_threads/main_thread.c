// Cette version est considérée comme la plus "légère" car les threads partagent naturellement la mémoire du processus. Il n'y aura pas besoin de mmap, shm_open ou de fichiers.

// On s'appuie sur les slide 140 et suivants et l'exemple pratique du Slide 158.

// Le Concept du Cours
// Mémoire Partagée par défaut : Contrairement aux processus (fork), les threads partagent les variables globales.
// Solution : On déclare simplement notre structure shared_data_t et nos sémaphores en variables globales.
// Création : On utilise pthread_create pour lancer des fonctions (producteur et consommateur) en parallèle.
// Synchronisation : On utilise des sémaphores anonymes (sem_init), mais cette fois configurés pour les threads (pas besoin de les nommer /sem_...).

// ------------------------------------------------------------------------------------------------

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include <semaphore.h>
#include <time.h>

// On garde la même constante que dans le fork
#define N 10 

// Structure identique à la version fork
// Les threads partagent cette structure via une variable globale ou un pointeur
typedef struct {
    int messages[N]; // le tableau de 10 entiers
    int in;  // indice écriture
    int out; // indice lecture
    // On met les sémaphores DANS la structure comme pour le fork
    sem_t s1; // Emplacements vides
    sem_t s2; // Emplacements pleins
} info_partagee;

// Variable globale : Les threads partagent naturellement la mémoire du processus.
// Pas besoin de mmap ici.
info_partagee donnee_partagee; 

// Fonction du PRODUCTEUR (équivalent du if(fork()==0)) 
void *producteur(void *arg) {
    // On récupère le pointeur vers la structure partagée
    info_partagee *mp = (info_partagee *)arg;

    srand(time(NULL)); // Init de l'aléatoire pour ce thread

    for(int i=0; i<20; i++) { // On produit 20 entiers (comme dans le fork)

        int x = rand() % 100; // On genere un entier
        
        sem_wait(&mp->s1); // Si s1=0 (pas de place vide), on attend
        
        mp->messages[mp->in] = x; // On écrit le nombre
        
        printf("Producteur (Thread): J'ai écrit le nombre %d dans l'emplacement %d\n", x, mp->in);

        mp->in = (mp->in + 1) % N; // Gestion circulaire de l'index

        sem_post(&mp->s2); // On signale qu'il y a un message (s2++)
        
        sleep(1); // Pause par précaution
    }
    pthread_exit(NULL); // Fin du thread
}

// Fonction du CONSOMMATEUR (équivalent du else)
void *consommateur(void *arg) {
    info_partagee *mp = (info_partagee *)arg;

    for(int i=0; i<20; i++) { // On consomme exactement 20 fois
        
        sem_wait(&mp->s2); // Si s2=0 (pas de message), on attend

        int y = mp->messages[mp->out]; // On lit la valeur

        printf("\t\tConsommateur (Thread): J'ai lu le nombre %d dans l'emplacement %d\n", y, mp->out);

        mp->out = (mp->out + 1) % N; // Gestion circulaire

        sem_post(&mp->s1); // On signale qu'une place s'est libérée (s1++)
    }
    pthread_exit(NULL); // Fin du thread
}

int main() {

    // Pointeur pour simplifier la notation et ressembler au code fork
    info_partagee *mp = &donnee_partagee;

    // Initialisation des indices
    mp->in = 0;
    mp->out = 0;

    // Initialisation des sémaphores (sem_init)
    // Attention : le 2ème paramètre est 0 car on partage entre threads du même processus
    // (Dans le fork c'était 1 pour partager entre processus)
    sem_init(&mp->s1, 0, N); // N places vides au début
    sem_init(&mp->s2, 0, 0); // 0 place pleine au début

    // Création des threads (Identifiants)
    pthread_t thread_prod, thread_cons;

    // Lancement des threads (équivalent des fork)
    // On passe l'adresse de 'donnee_partagee' en argument
    if (pthread_create(&thread_prod, NULL, producteur, (void*)mp) != 0) {
        perror("Erreur création thread producteur");
        exit(1);
    }

    if (pthread_create(&thread_cons, NULL, consommateur, (void*)mp) != 0) {
        perror("Erreur création thread consommateur");
        exit(1);
    }

    // Attente de la fin des threads (équivalent du wait(NULL))
    pthread_join(thread_prod, NULL);
    pthread_join(thread_cons, NULL);

    // Nettoyage
    sem_destroy(&mp->s1);
    sem_destroy(&mp->s2);
    
    // Pas de munmap ni de shm_unlink car c'est de la mémoire standard du processus

    return 0;
}