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
    int messages[N]; 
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

void *producteur(void *arg) {
    info_partagee *mp = (info_partagee *)arg;
    for(int i=0; i<100; i++) { // Boucle plus longue pour laisser le temps de faire CTRL+C
        int x = i;
        sem_wait(&mp->s1); 
        mp->messages[mp->in] = x; 
        printf("Producteur: Ecrit %d\n", x);
        mp->in = (mp->in + 1) % N; 
        sem_post(&mp->s2); 
        sleep(1); 
    }
    pthread_exit(NULL); 
}

void *consommateur(void *arg) {
    info_partagee *mp = (info_partagee *)arg;
    for(int i=0; i<100; i++) { 
        sem_wait(&mp->s2); 
        int y = mp->messages[mp->out]; 
        printf("\t\tConsommateur: Lu %d\n", y);
        mp->out = (mp->out + 1) % N; 
        sem_post(&mp->s1); 
    }
    pthread_exit(NULL); 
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