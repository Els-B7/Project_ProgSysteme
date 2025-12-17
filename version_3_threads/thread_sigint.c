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

#define N 10 

// On stocke l'ID du thread principal pour pouvoir le reconnaitre dans le handler
pthread_t thread_principal_id;

typedef struct {
    int messages[N][100]; 
    int in; 
    int out; 
    sem_t s1; 
    sem_t s2; 
} info_partagee;

info_partagee donnee_partagee; 

// Fonction de gestion du signal (Bonus exploratoire)
void interception_signal(int sig) {
    // On vérifie qui a recu le signal en comparant l'ID du thread courant avec celui du main
    if (pthread_equal(pthread_self(), thread_principal_id)) {
        printf("\n\n[SIGNAL] C'est le PROCESSUS PRINCIPAL (Main) qui a intercepté le signal ! On arrête tout.\n");
    } else {
        printf("\n\n[SIGNAL] C'est un THREAD OUVRIER (Prod ou Cons) qui a intercepté le signal ! Message différent !\n");
    }
    // On quitte proprement (exit ferme tout le processus)
    exit(0);
}

// Fonction du PRODUCTEUR (équivalent du if(fork()==0)) 
void *producteur(void *arg) {
    // On récupère le pointeur vers la structure partagée
    info_partagee *mp = (info_partagee *)arg;

    srand(time(NULL)); // Init de l'aléatoire pour ce thread

    // SETUP COMMUNICANT / Producteur
    // Le producteur crée le tube nommé (Slide 74)
    mkfifo("/tmp/pipe_prod", 0666); 
    
    // Ouverture en lecture NON BLOQUANTE (TP 2.2)
    // Cela permet de ne pas bloquer le producteur si le communicant ne parle pas.
    int fd_comm = open("/tmp/pipe_prod", O_RDONLY | O_NONBLOCK); 
    char buffer_comm[128];

    while(1) { 
        // On prépare le message (meme message pour producteur et consommateur)
        // On écrit temporairement dans un buffer avant de le mettre en mémoire partagée
        char buffer_temp[100];
        sprintf(buffer_temp, "Projet Systeme", mp->in);
        
        sem_wait(&mp->s1); // Si s1=0 (pas de place vide), on attend
        
        // ECOUTE DU COMMUNICANT / Producteur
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

        // On copie le string dans la mémoire partagée
        strcpy(mp->messages[mp->in], buffer_temp); 
        
        printf("Producteur: thread_sigint] J'ai écrit le message '%s' dans l'emplacement %d\n", buffer_temp, mp->in);

        mp->in = (mp->in + 1) % N; // Gestion circulaire de l'index

        sem_post(&mp->s2); // On signale qu'il y a un message (s2++)
        
        sleep(1); // Pause par précaution
    }
    pthread_exit(NULL); // Fin du thread
}

// Fonction du CONSOMMATEUR (équivalent du else)
void *consommateur(void *arg) {
    info_partagee *mp = (info_partagee *)arg;

    // SETUP COMMUNICANT CONSOMMATEUR / Consommateur
    // Le consommateur s'assure que son tube d'écoute existe (Slide 74)
    mkfifo("/tmp/pipe_cons", 0666);
    
    // Le descripteur est ouvert avec O_NONBLOCK (TP 2.2)
    // Ainsi, le consommateur ne bloque pas s'il n'y a pas de message du communicant
    int fd_comm_cons = open("/tmp/pipe_cons", O_RDONLY | O_NONBLOCK);
    char buffer_cons[128];

    while(1) { 
        
        // ECOUTE DU COMMUNICANT / Consommateur
        // Le consommateur vérifie s'il a reçu un ordre
        int lu = read(fd_comm_cons, buffer_cons, 128);
        
        if (lu > 0) {
            buffer_cons[lu] = '\0'; // Sécurité chaîne C
            
            if (strcmp(buffer_cons, "stop") == 0) {
                printf("\n[Consommateur] Ordre STOP reçu. Arrêt des opérations.\n");
                
                // On tue le fils pour ne pas laisser de processus orphelin
                // kill(0, SIGKILL) envoie le signal à tout le groupe de processus
                kill(0, SIGKILL); 
                exit(0);
            } else {
                // Si ce n'est pas stop, c'est un message à afficher (Consigne : "c [string]")
                printf("[Consommateur] MESSAGE DU COMMUNICANT : %s\n", buffer_cons);
            }
        }

        sem_wait(&mp->s2); // Si s2=0 (pas de message), on attend

        // On lit la valeur (chaine de caractères)
        // On affiche directement le contenu de la case mémoire
        printf("\t\tConsommateur: thread_sigint: J'ai lu le message '%s'à l'emplacement %d\n", mp->messages[mp->out], mp->out);

        mp->out = (mp->out + 1) % N; // Gestion circulaire

        sem_post(&mp->s1); // On signale qu'une place s'est libérée (s1++)
    }
    pthread_exit(NULL); // Fin du thread
}

int main() {
    // On sauvegarde l'ID du main dès le début
    thread_principal_id = pthread_self();

    // On associe le signal SIGINT (Ctrl+C) à notre fonction
    signal(SIGINT, interception_signal);

    info_partagee *mp = &donnee_partagee;
    mp->in = 0;
    mp->out = 0;

    sem_init(&mp->s1, 0, N); 
    sem_init(&mp->s2, 0, 0); 

    pthread_t thread_prod, thread_cons;

    if (pthread_create(&thread_prod, NULL, producteur, (void*)mp) != 0) exit(1);
    if (pthread_create(&thread_cons, NULL, consommateur, (void*)mp) != 0) exit(1);

    // Le main attend ici. Si tu fais CTRL+C pendant l'exécution :
    // - Soit le main l'intercepte (souvent le cas lors du join)
    // - Soit un des threads l'intercepte (si le main est occupé ailleurs ou selon l'OS)
    pthread_join(thread_prod, NULL);
    pthread_join(thread_cons, NULL);

    sem_destroy(&mp->s1);
    sem_destroy(&mp->s2);
    
    return 0;
}