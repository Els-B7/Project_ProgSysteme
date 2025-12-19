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

// Structure identique à la version fork
// Les threads partagent cette structure via une variable globale ou un pointeur
typedef struct {
    int messages[N]; //on se restreint à un tableau de 10 entier 
    int in;  //indice ou le producteur va écrire
    int out; //indice ou le consommateur va lire
    // On met les sémaphores DANS la structure comme pour le fork
    sem_t s1; //Semaphore pour les emplacements vides = nb cases libres
    sem_t s2; //Semaphore pour les emplacements pleins = nb cases pleines
} info_partagee;

// [difference avec fork] Mémoire Partagée Automatique
// Contrairement au Fork où il faut faire un mmap pour partager de la mémoire,
// ici les Threads vivent dans le même processus. Ils voient tous les deux cette variable globale.
// C'est plus simple, mais si un thread corrompt la mémoire, tout plante.
info_partagee donnee_partagee;

// Fonction du PRODUCTEUR (équivalent du if(fork()==0)) 
// On utilise 'void *' car c'est le type de fonction obligatoire demandé par pthread_create
void *producteur(void *arg) {
    // On récupère le pointeur vers la structure partagée
    // On doit convertir (caster) le pointeur générique "arg" en "info_partagee*" pour l'utiliser
    info_partagee *mp = (info_partagee *)arg;

    // srand/time : On initialise le générateur aléatoire avec l'heure actuelle
    // pour avoir des nombres différents à chaque exécution.
    srand(time(NULL)); // Init de l'aléatoire pour ce thread

    // SETUP COMMUNIQUANT / Producteur: prépare le tube FIFO et le buffer pour recevoir des messages externes
    // mkfifo : On demande au système de créer le fichier tube spécial sur le disque
    // Le producteur crée le tube nommé (Slide 74)
    mkfifo("/tmp/pipe_prod", 0666); 
    
    // Ouverture en lecture NON BLOQUANTE (TP 2.2)
    // open avec O_NONBLOCK : On ouvre le tube sans attendre qu'un écrivain soit là. 
    // Cela permet de ne pas bloquer le producteur si le communicant ne parle pas.
    int fd_comm = open("/tmp/pipe_prod", O_RDONLY | O_NONBLOCK); 
    char buffer_comm[128];

    while(1) { // On produit 20 entiers (comme dans le fork)

        // rand : On demande au système un nombre aléatoire
        int x = rand() % 100; // On genere un entier
        
        // sem_wait (Opération P) : On regarde si s1 > 0. 
        // Si s1=0, on demande au système d'endormir le thread ici.
        sem_wait(&mp->s1); // Si s1=0 (pas de place vide), on attend

        // ECOUTE DU COMMUNICANT / Producteur
        // read : On essaie de lire. Grâce à O_NONBLOCK, si c'est vide, ça renvoie -1 tout de suite au lieu de bloquer.
        // Le programme tente de lire. Renvoie -1 immédiatement si vide (grâce à O_NONBLOCK)
        int lu = read(fd_comm, buffer_comm, 128);
        
        if (lu > 0) {
            buffer_comm[lu] = '\0'; // On termine la chaîne proprement
            
            // strcmp : On compare le contenu du buffer avec "stop"
            // Gestion de l'arrêt
            if (strcmp(buffer_comm, "stop") == 0) {
                printf("[Producteur] Ordre STOP reçu. Arrêt immédiat.\n");
                // exit : On demande au système de tuer tout le processus (threads inclus)
                exit(0); 
            } else {
                // atoi : On convertit la chaine de caractères en nombre entier (int)
                // Conversion de la chaîne reçue en entier pour l'injecter
                int val = atoi(buffer_comm);
                printf("[Producteur] Valeur reçue du communicant : %d\n", val);
                
                // On écrase la valeur aléatoire par celle du communicant
                x = val; 
            }
        }
        
        mp->messages[mp->in] = x; // On écrit le nombre
        
        printf("[Producteur: thread_int] J'ai écrit %d dans l'emplacement %d\n", x, mp->in);

        mp->in = (mp->in + 1) % N; // Gestion circulaire de l'index

        // sem_post (Opération V) : On a fini d'écrire. On incrémente s2.
        // Si le consommateur dormait, le système le réveille.
        sem_post(&mp->s2); // On signale qu'il y a un message (s2++)
        
        // sleep : On met le thread en pause 1 seconde
        sleep(1); // Pause par précaution
    }
    // pthread_exit : On termine proprement l'exécution de ce thread uniquement
    pthread_exit(NULL); // Fin du thread
}

// Fonction du CONSOMMATEUR (équivalent du else)
void *consommateur(void *arg) {
    info_partagee *mp = (info_partagee *)arg;

    // SETUP COMMUNICANT / CONSOMMATEUR 
    // Le consommateur s'assure que son tube d'écoute existe (Slide 74)
    mkfifo("/tmp/pipe_cons", 0666);
    
    // Le descripteur est ouvert avec O_NONBLOCK (TP 2.2)
    // Ainsi, le consommateur ne bloque pas s'il n'y a pas de message du communicant
    int fd_comm = open("/tmp/pipe_cons", O_RDONLY | O_NONBLOCK);
    char buffer_comm[128];
        
    while(1) { // On consomme exactement 20 fois
        
        // ECOUTE DU COMMUNICANT / Consommateur
        // Le consommateur vérifie s'il a reçu un ordre
        int lu = read(fd_comm, buffer_comm, 128);
        
        if (lu > 0) {
            buffer_comm[lu] = '\0'; // Sécurité chaîne C
            
            if (strcmp(buffer_comm, "stop") == 0) {
                printf("\n[Consommateur] Ordre STOP reçu. Arrêt des opérations.\n");
                
                // On tue le fils pour ne pas laisser de processus orphelin
                // kill(0, SIGKILL) envoie le signal à tout le groupe de processus
                // Comme on est en thread, cela tue le processus principal et tout s'arrête net.
                kill(0, SIGKILL); 
                exit(0);
            } else {
                // Si ce n'est pas stop, c'est un message à afficher (Consigne : "c [string]")
                printf("[Consommateur] MESSAGE DU COMMUNICANT : %s\n", buffer_comm);
            }
        }

        // sem_wait : On attend qu'il y ait un message (s2 > 0). Sinon on dort.
        sem_wait(&mp->s2); // Si s2=0 (pas de message), on attend

        int y = mp->messages[mp->out]; // On lit la valeur

        printf("[Consommateur: thread_int] J'ai lu %d dans l'emplacement %d\n", y, mp->out);

        mp->out = (mp->out + 1) % N; // Gestion circulaire

        // sem_post : On libère une place. On incrémente s1.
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
    // pthread_t stocke l'ID unique que le système donne au thread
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
    // pthread_join : On bloque le main() ici tant que les threads n'ont pas fini.
    pthread_join(thread_prod, NULL);
    pthread_join(thread_cons, NULL);

    // Nettoyage
    // sem_destroy : On dit au système qu'on a fini avec ces sémaphores
    sem_destroy(&mp->s1);
    sem_destroy(&mp->s2);
    
    // Pas de munmap ni de shm_unlink car c'est de la mémoire standard du processus

    return 0;
}