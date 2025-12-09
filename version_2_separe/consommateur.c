#include "../common.h"

// Exemple du Slide 96 (partie else qui rejoint).

int main() {
    // Donne le temps au producteur de tout créer
    printf("[Consommateur] Tentative de connexion dans 1 seconde...\n");
    sleep(1);
    
    // Ouverture de la Mémoire Partagée (shm_open)
    // Slide 96 : On n'utilise PAS O_CREAT ici, juste O_RDWR

    int fd = shm_open(SHM_NAME, O_RDWR, 0644);
    if (fd == -1) { 
        perror("Erreur shm_open (Lance le producteur d'abord !)"); 
        exit(1); 
    }

    // Mappage (mmap)
    // Exactement comme le producteur
    shared_data_t *shared_data = mmap(NULL, sizeof(shared_data_t), 
                                      PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (shared_data == MAP_FAILED) { perror("mmap"); exit(1); }
    close(fd);

    // Ouverture des Sémaphores
    // Voir Slide 130 : On met 0 comme valeur d'initialisation car ils existent déjà
    sem_t *sem_vide = sem_open(SEM_VIDE, 0);
    sem_t *sem_plein = sem_open(SEM_PLEIN, 0);
    sem_t *sem_mutex = sem_open(SEM_MUTEX, 0);

    if (sem_vide == SEM_FAILED || sem_plein == SEM_FAILED || sem_mutex == SEM_FAILED) {
        perror("Erreur sem_open (Lance le producteur d'abord !)");
        exit(1);
    }

    printf("[Consommateur] Connecté. Je commence à lire.\n");

    // BOUCLE DE CONSOMMATION 
    // Meme logique que la v1 (main_fork.c), pour le consommateur
    // P(plein), P(mutex), lecture, V(mutex), V(vide)

    while (1) {
        sleep(2);

        // Attendre qu'il y ait quelque chose à lire (P(sem_plein))
        sem_wait(sem_plein);

        // Verrouiller l'accès aux index/données (P(sem_mutex))
        sem_wait(sem_mutex);

        // Lecture de la donnée
        int val = shared_data->buffer[shared_data->out];
        printf("\t\t[Consommateur PID:%d] Lit %d à l'index %d\n", getpid(), val, shared_data->out);
            
        // MAJ index circulaire
        shared_data->out = (shared_data->out + 1) % N;

        // Déverrouiller (V(sem_mutex));
        sem_post(sem_mutex);

        // Signaler qu'une place c'est libérer (V(sem_vide))
        sem_post(sem_vide);
    }


    // Le nettoyage (unlink) se fera plus tard avec la gestion des signaux
    // Lorsque l'on coupe avec ctrl c, les fichiers restent dans /dev/shm
    // C'est le producteur qui nettoie au début de son exécution suivante.

    return 0;
}