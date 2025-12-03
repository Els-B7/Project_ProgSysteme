#include "../common.h"
#include <sys/wait.h> // Pour wait()
#include <time.h> // Pour rand()/time()
#include <signal.h> // Pour la gestion des signaux

// Pointeurs globaux (pour le nettoyage)
sem_t *sem_vide = NULL;
sem_t *sem_plein = NULL;
sem_t *sem_mutex = NULL;
shared_data_t *shared_data = NULL;

// Fonction de nettoyage (appel avant chaque exit)

void nettoyage() {
    printf("\nNettoyage des ressources partagées...\n");
    // Fermeture et destruction des sémaphores
    if(sem_vide) {
        sem_close(sem_vide);
        sem_unlink(SEM_VIDE);
    }

    if(sem_plein) {
        sem_close(sem_plein);
        sem_unlink(SEM_PLEIN);
    }

    if(sem_mutex) {
        sem_close(sem_mutex);
        sem_unlink(SEM_MUTEX);
    }

    // Libération de la mémoire mappée

    if(shared_data) {
        munmap(shared_data, sizeof(shared_data_t));
    }
}

int main() {
    // Nettoyage au cas ou
    sem_unlink(SEM_MUTEX);
    sem_unlink(SEM_VIDE);
    sem_unlink(SEM_PLEIN);

    // Création de la mémoire partagé anonyme (mmap)

    // Mappage de la taille de notre structure shared_data_t
    shared_data = mmap(NULL, sizeof(shared_data_t), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);

    if (shared_data == MAP_FAILED) {
        perror("Erreur mmap");
        exit(1); // Met fin à l'exécution de l'intégralité 
        // du processus courant, quel que soit l'endroit où la fonction est appelée
    }

    // Initialisation des index
    shared_data->in = 0;
    shared_data->out = 0;

    // Création des sémaphores nommés (sem_open)
    sem_mutex = sem_open(SEM_MUTEX, O_CREAT, 0644, 1);
    sem_vide = sem_open(SEM_VIDE, O_CREAT, 0644, N);
    sem_plein = sem_open(SEM_PLEIN, O_CREAT, 0644, 0);

    if (sem_mutex == SEM_FAILED || sem_vide == SEM_FAILED || sem_plein == SEM_FAILED) {
        perror("Erreur sem_open");
        nettoyage();
        exit(1);
    }
    printf("Ressources partagées initialisées : Prêt pour le fork\n");

    // Appel du fork et distribution des rôles
    pid_t pid = fork();

    if (pid < 0) {
        perror("Erreur lors du fork");
        nettoyage(); 
        exit(1);
    }

    // ================= DANS LE PROCESSUS FILS (PRODUCTEUR) =================

    if (pid == 0) {
        // Le fils devient le producteur
        srand(time(NULL) ^ getpid()); // Grain aléatoire pour le Fils
        printf("[Producteur PID:%d] Je commence à produire...\n", getpid());

        while (1) { // Boucle sans condition d'arrêt (modélise le comportement attendu 
                    //d'un processus système)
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

        exit(0); // Normalement jamais atteint
    } 

    // ================= DANS LE PROCESSUS PÈRE (CONSOMMATEUR/NETTOYEUR) =================

    else {
        // Le Père devient le Consommateur
        printf("[Consommateur PID:%d] J'attends les données de mon fils (%d)...\n", getpid(), pid);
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

        // NETTOYAGE FINAL
        // Attente théorique du fils (pour le nettoyage des zombies)
        wait(NULL); 
        nettoyage();
    }

    return 0; // Le Père quitte.

}