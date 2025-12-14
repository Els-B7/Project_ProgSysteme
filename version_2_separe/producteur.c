#include "../common.h"
#include <time.h>

// Dans la version 1, la mémoire était anonyme et héritée. Ici, les processus ne se connaissent pas. Ils doivent utiliser un nom (défini dans common.h) pour retrouver la ressource dans le système.

// Le Producteur (Créateur) : Doit créer la zone (O_CREAT) et surtout définir sa taille (ftruncate).
// Le Consommateur (Utilisateur) : Doit seulement ouvrir la zone existante et récupérer sa taille (ou utiliser sizeof puisqu'on a common.h)

// Ce programme doit lancer l'initialisation. Slide 96 (partie if (fork() == 0) qui crée) et Slide 137.

int main() {
    // Nettoyage préventif (shm_unlink et sem_unlink)
    // C'est une sécurité au cas où une exécution précédente a mal fini.
    shm_unlink(SHM_NAME); 
    sem_unlink(SEM_VIDE);
    sem_unlink(SEM_MUTEX);
    sem_unlink(SEM_PLEIN);
    
    // Création de la mémoire partagée (shm_open)
    // Slide 96 : Utilise O_CREAT | O_RDWR et les droits 0644
    int fd = shm_open(SHM_NAME, O_CREAT | O_RDWR, 0644);
    if (fd == -1) { perror("shm_open"); exit(1); }

    // Définition de la taille (ftruncate) - ÉTAPE IMPORTANTE
    // Slide 95 : "utiliser ftruncate pour définir la taille"
    if (ftruncate(fd, sizeof(shared_data_t)) == -1) { perror("ftruncate"); exit(1); }

    // Mappage (mmap)
    // Slide 87 : Pas de MAP_ANONYMOUS ici
    shared_data_t *shared_data = mmap(NULL, sizeof(shared_data_t), 
                                      PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (shared_data == MAP_FAILED) { perror("mmap"); exit(1); }
    close(fd); // On peut fermer le descripteur après le mmap 

    // Initialisation des variables (in, out) à 0
    shared_data->in = 0;
    shared_data->out = 0;

    // Création des Sémaphores (sem_open)
    // Slide 129 : Utilise O_CREAT avec les valeurs initiales (N, 0, 1)
    sem_t *sem_vide = sem_open(SEM_VIDE, O_CREAT, 0644, N);
    if (sem_vide == SEM_FAILED) { 
        perror("Erreur sem_open SEM_VIDE"); 
        exit(1); 
    }

    /* Le sémaphore 'plein' doit démarrer à 0 (aucune case remplie) */
    sem_t *sem_plein = sem_open(SEM_PLEIN, O_CREAT, 0644, 0);
    if (sem_plein == SEM_FAILED) { 
        perror("Erreur sem_open SEM_PLEIN"); 
        exit(1); 
    }

    sem_t *sem_mutex = sem_open(SEM_MUTEX, O_CREAT, 0644, 1);
    if (sem_mutex == SEM_FAILED) { 
        perror("Erreur sem_open SEM_MUTEX"); 
        exit(1); 
    }

    printf("[Producteur] Prêt. Je commence à produire.\n");
    srand(time(NULL) ^ getpid());

    // BOUCLE DE PRODUCTION 
    // Meme logique que la v1 (main_fork.c), pour le producteur
    // P(vide), P(mutex), écriture, V(mutex), V(plein)

    while (1) { // Boucle sans condition d'arrêt (modélise le comportement attendu d'un processus système)
        sleep(1);
        int val = rand() % 100; // Produit un entier aléatoire
            
        // Attendre qu'il y est une place libre (P(sem_vide))
        sem_wait(sem_vide);

        // Verouiller l'accès aux données/index (P(sem_mutex))
        sem_wait(sem_mutex);

        // Ecriture de la donnée
        shared_data->buffer[shared_data->in] = val;
        printf("[Producteur PID:%d] Écrit %d à l'index %d\n", getpid(), val, shared_data->in);

        // MAJ de l'index circulaire
        shared_data->in = (shared_data->in + 1) % N; // Retourne à 0 si shared_data->in + 1 = N

        // Deverouiller l'accès aux données/index (V(sem_mutex))
        sem_post(sem_mutex);

        // Signaler si il y a un nouvelle element plein (V(sem_plein))
        sem_post(sem_plein);
    }

    return 0;
}



