// Cette version est considérée comme la plus "légère" car les threads partagent naturellement la mémoire du processus. Il n'y aura pas besoin de mmap, shm_open ou de fichiers.

// On s'appuie sur les slide 140 et suivants et l'exemple pratique du Slide 158.

// Le Concept du Cours
// Mémoire Partagée par défaut : Contrairement aux processus (fork), les threads partagent les variables globales.
// Solution : On déclare simplement notre structure shared_data_t et nos sémaphores en variables globales.
// Création : On utilise pthread_create pour lancer des fonctions (producteur et consommateur) en parallèle.
// Synchronisation : On utilise des sémaphores anonymes (sem_init), mais cette fois configurés pour les threads (pas besoin de les nommer /sem_...).

// ------------------------------------------------------------------------------------------------

#include "../common.h"
#include <pthread.h>
#include <time.h>

// Variables globales (Partagées par tous les threads) 
// Plus besoin de mmap. Les threads voient ces variables directement.
shared_data_t shared_data;

// Sémaphores (Directement les structures, pas des pointeurs)
sem_t sem_vide;
sem_t sem_plein;
sem_t sem_mutex;

// Routine du producteur
void *producteur(void *arg) {
    printf("[Producteur] Thread lancé.\n");
    srand(time(NULL));

    while (1) {
        sleep(1);
        int val = rand() % 100;

        // Attente d'une place libre
        sem_wait(&sem_vide);
        // Verrouillage
        sem_wait(&sem_mutex);

        // Section Critique
        shared_data.buffer[shared_data.in] = val;
        printf("[Producteur] Écrit %d à l'index %d\n", val, shared_data.in);
        shared_data.in = (shared_data.in + 1) % N;

        // Déverrouillage
        sem_post(&sem_mutex);
        // Signal donnée prête
        sem_post(&sem_plein);
    }

    pthread_exit(NULL);
}

// Routine du consommateur
void *consommateur(void *arg) {
    printf("[Consommateur] Thread lancé.\n");
    while (1) {
        sleep(2);

        // Attente donnée
        sem_wait(&sem_plein);
        // Verrouillage
        sem_wait(&sem_mutex);

        // Section critique
        int val = shared_data.buffer[shared_data.out];
        printf("\t\t[Consommateur] Lit %d à l'index %d\n", val, shared_data.out);
        shared_data.out = (shared_data.out + 1) % N;

        // Déverrouillage
        sem_post(&sem_mutex);
        // Signal place libre
        sem_post(&sem_vide);
    }
    pthread_exit(NULL);
}


int main() {
    // Initialisation des Sémaphores (sem_init)
    // Param 2 = 0 : Partagé entre threads du même processus
    // Param 3 : Valeur initiale
    sem_init(&sem_vide, 0, N);
    sem_init(&sem_plein, 0, 0);
    sem_init(&sem_mutex, 0, 1);

    // Initialisation des index
    shared_data.in = 0;
    shared_data.out = 0;

    printf("--- Version 3 (Threads) Démarrée ---\n");

    // Création des threads
    pthread_t thread_prod, thread_cons;

    // pthread_create(pointeur_thread, attributs, fonction, arguments)
    if (pthread_create(&thread_prod, NULL, producteur, NULL) != 0) {
        perror("Erreur création thread producteur");
        exit(1);
    }

    if (pthread_create(&thread_cons, NULL, consommateur, NULL) != 0) {
        perror("Erreur création thread consommateur");
        exit(1);
    }

    // Attente de la fin des threads (Join)
    // Le main attend ici indéfiniment car les threads ont des boucles while(1)
    pthread_join(thread_prod, NULL);
    pthread_join(thread_cons, NULL);

    // Destruction des sémaphores (si on sort de la boucle)
    sem_destroy(&sem_vide);
    sem_destroy(&sem_plein);
    sem_destroy(&sem_mutex);

    return 0;
}

