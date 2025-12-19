#define _GNU_SOURCE // Active certaines extensions GNU pour garantir l'accès à certaines 
// fonctionnalités systeme

//Toutes les libraires dont l'on aura besoin: 

// Librairies de base UNIX (fork, wait, appels POSIX...)
#include <sys/wait.h>
#include <sys/types.h>
#include <stdio.h>
#include <unistd.h>

#include <signal.h> // Gestion des signaux (SIGINT, KILL...)

#include <semaphore.h> // Pour la synchronisation des accès
#include <sys/mman.h> // Pour la mémoire partagé entre pere et fils

#include <fcntl.h>    // Pour O_NONBLOCK, O_RDONLY
#include <sys/stat.h> // Pour mkfifo

#include <string.h>   // Pour strcmp
#include <stdlib.h>   // Pour atoi (version int)
#include <time.h>

#define N 10 // Taille du buffer circulaire., 10 c'est arbitraire on aurait pu mettre 5
//Buffer = zone de mémoire qui sert à stocker temporairement des données (tableau, liste chainé...)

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

// [difference avec fork] Mémoire Partagée Automatique
// Contrairement au Fork où il faut faire un mmap pour partager de la mémoire,
// ici les Threads vivent dans le même processus. Ils voient tous les deux cette variable globale.
// C'est plus simple, mais si un thread corrompt la mémoire, tout plante.
info_partagee donnee_partagee;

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
        
        printf("[Producteur: thread_string]: J'ai écrit le message '%s' à l'emplacement %d\n", buffer_temp, mp->in);

        mp->in = (mp->in + 1) % N; // Gestion circulaire de l'index

        sem_post(&mp->s2); // On signale qu'il y a un message (s2++)
        
        sleep(1); // Pause par précaution
    }
    pthread_exit(NULL); // Fin du thread
}

// Fonction du CONSOMMATEUR (équivalent du else)
void *consommateur(void *arg) {
    info_partagee *mp = (info_partagee *)arg;

    // SETUP COMMUNICANT / Consommateur
    // Le consommateur s'assure que son tube d'écoute existe (cf. Slide 74)
    mkfifo("/tmp/pipe_cons", 0666);
    
    // Le descripteur est ouvert avec O_NONBLOCK (cf. TP 2.2)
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
        printf("\t\t[Consommateur: thread_string] J'ai lu le message '%s' dans l'emplacement %d\n", mp->messages[mp->out], mp->out);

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

    // [difference avec le fork] Initialisation Sémaphore (Le paramètre '0')
    // Dans le fork, on mettait '1' (partagé entre processus).
    // Ici on met '0' pour dire "partagé entre threads du même processus".
    sem_init(&mp->s1, 0, N); 
    sem_init(&mp->s2, 0, 0);

    // Création des threads (Identifiants)
    pthread_t thread_prod, thread_cons;

    // [difference avec le fork] 
    // Au lieu de fork() qui clone tout le processus (lourd, "Photocopie"),
    // pthread_create lance juste une fonction en parallèle dans le même espace mémoire.
    if (pthread_create(&thread_prod, NULL, producteur, (void*)mp) != 0) {
        // perror : Affiche l'erreur système exacte si ça échoue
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