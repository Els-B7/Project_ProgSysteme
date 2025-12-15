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

// On garde la même constante que dans le fork
#define N 10 

// Structure identique à la version fork mais adaptée pour des strings
// Les threads partagent cette structure via une variable globale ou un pointeur
typedef struct {
    char messages[N][100]; // le tableau de 10 chaines de caractères (max 99 char)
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

    // SETUP COMMUNICANT
    // -------------------------
    // Le producteur crée le tube nommé (cf. Slide 74)
    mkfifo("/tmp/pipe_prod", 0666); 
    
    // Ouverture en lecture NON BLOQUANTE (cf. TP 2.2)
    // Cela permet de ne pas bloquer le producteur si le communicant ne parle pas.
    int fd_comm = open("/tmp/pipe_prod", O_RDONLY | O_NONBLOCK); 
    char buffer_comm[128];
    // -------------------------

    for(int i=0; i<20; i++) { // On produit 20 messages

        // On prépare le message (meme message pour producteur et consommateur)
        // On écrit temporairement dans un buffer avant de le mettre en mémoire partagée
        char buffer_temp[100];
        sprintf(buffer_temp, "Message_Numero_%d_Genere_Par_Thread", i);
        
        sem_wait(&mp->s1); // Si s1=0 (pas de place vide), on attend
        
        // ECOUTE DU COMMUNICANT 
        // -----------------------------
        int lu = read(fd_comm, buffer_comm, 128);
        
        if (lu > 0) {
            buffer_comm[lu] = '\0'; // Sécurité
            
            if (strcmp(buffer_comm, "stop") == 0) {
                printf("[Producteur] Ordre STOP reçu. Arrêt.\n");
                exit(0);
            } else {
                // On remplace le message généré par celui du communicant
                printf("[Producteur] Remplacement du message par : '%s'\n", buffer_comm);
                
                // On copie le message du communicant dans le buffer qui sera envoyé
                strcpy(buffer_temp, buffer_comm); 
            }
        }
        // -----------------------------

        // On copie le string dans la mémoire partagée
        strcpy(mp->messages[mp->in], buffer_temp); 
        
        printf("Producteur (Thread): J'ai écrit '%s' dans l'emplacement %d\n", buffer_temp, mp->in);

        mp->in = (mp->in + 1) % N; // Gestion circulaire de l'index

        sem_post(&mp->s2); // On signale qu'il y a un message (s2++)
        
        sleep(1); // Pause par précaution
    }
    pthread_exit(NULL); // Fin du thread
}

// Fonction du CONSOMMATEUR (équivalent du else)
void *consommateur(void *arg) {
    info_partagee *mp = (info_partagee *)arg;

    // SETUP COMMUNICANT CONSOMMATEUR 
    // --------------------------------------
    // Le consommateur s'assure que son tube d'écoute existe (cf. Slide 74)
    mkfifo("/tmp/pipe_cons", 0666);
    
    // Le descripteur est ouvert avec O_NONBLOCK (cf. TP 2.2)
    // Ainsi, le consommateur ne bloque pas s'il n'y a pas de message du communicant
    int fd_comm_cons = open("/tmp/pipe_cons", O_RDONLY | O_NONBLOCK);
    char buffer_cons[128];
    // --------------------------------------

    for(int i=0; i<20; i++) { // On consomme exactement 20 fois
        
        // ECOUTE DU COMMUNICANT
        // -----------------------------
        // Le consommateur vérifie s'il a reçu un ordre
        int lu = read(fd_comm_cons, buffer_cons, 128);
        
        if (lu > 0) {
            buffer_cons[lu] = '\0'; // Sécurité chaîne C
            
            if (strcmp(buffer_cons, "stop") == 0) {
                printf("\n[Pere/Consommateur] Ordre STOP reçu. Arrêt des opérations.\n");
                
                // Optionnel : On tue le fils pour ne pas laisser de processus orphelin
                // kill(0, SIGKILL) envoie le signal à tout le groupe de processus
                kill(0, SIGKILL); 
                exit(0);
            } else {
                // Si ce n'est pas stop, c'est un message à afficher (Consigne : "c [string]")
                printf("\n[Pere/Consommateur] ----------------------------------------\n");
                printf("[Pere/Consommateur] MESSAGE DU COMMUNICANT : %s\n", buffer_cons);
                printf("[Pere/Consommateur] ----------------------------------------\n\n");
            }
        }
        // -----------------------------

        sem_wait(&mp->s2); // Si s2=0 (pas de message), on attend

        // On lit la valeur (chaine de caractères)
        // On affiche directement le contenu de la case mémoire
        printf("\t\tConsommateur (Thread): J'ai lu '%s' dans l'emplacement %d\n", mp->messages[mp->out], mp->out);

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
    
    return 0;
}