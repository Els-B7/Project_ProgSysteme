#define _GNU_SOURCE 
// Active certaines extensions GNU pour garantir l'accès à certaines fonctionnalités systeme

// Toutes les libraires dont l'on aura besoin: 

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
// Buffer = zone de mémoire qui sert à stocker temporairement des données (tableau, liste chainé...)

// On stocke l'ID du thread principal pour pouvoir le reconnaitre dans le handler
pthread_t thread_principal_id;

typedef struct {
    int messages[N][100]; 
    int in; 
    int out; 
    sem_t s1; 
    sem_t s2; 
} info_partagee;

// [difference avec fork] Mémoire Partagée Automatique
// Contrairement au Fork où il faut faire un mmap pour partager de la mémoire,
// ici les Threads vivent dans le même processus. Ils voient tous les deux cette variable globale.
// C'est plus simple, mais si un thread corrompt la mémoire, tout plante.
info_partagee donnee_partagee;

// Fonction de gestion du signal (Bonus exploratoire)
void interception_signal(int sig) {
    // On appelle pthread_self() pour demander au noyau l'identifiant unique du thread en cours d'exécution.
    // On utilise pthread_equal() pour comparer cet ID avec celui stocké globalement.
    // On vérifie qui a recu le signal en comparant l'ID du thread courant avec celui du main
    if (pthread_equal(pthread_self(), thread_principal_id)) {
        printf("\n\n[SIGNAL] C'est le PROCESSUS PRINCIPAL (Main) qui a intercepté le signal ! On arrête tout.\n");
    } else {
        printf("\n\n[SIGNAL] C'est un THREAD OUVRIER (Prod ou Cons) qui a intercepté le signal !\n");
    }
    // On appelle l'appel système exit(). Cela demande au noyau de terminer immédiatement le processus,
    // de désallouer toute la mémoire virtuelle associée, de fermer tous les descripteurs de fichiers ouverts
    // et de tuer tous les threads appartenant à ce processus.
    // On quitte proprement (exit ferme tout le processus)
    exit(0);
}

// Fonction du PRODUCTEUR (équivalent du if(fork()==0)) 
void *producteur(void *arg) {
    // On récupère le pointeur vers la structure partagée
    info_partagee *mp = (info_partagee *)arg;

    // On initialise le générateur de nombres aléatoires avec l'heure actuelle (appel système time())
    // pour que la séquence aléatoire soit différente à chaque exécution.
    srand(time(NULL)); // Init de l'aléatoire pour ce thread

    // SETUP COMMUNICANT / Producteur
    // Le producteur crée le tube nommé (Slide 74)
    // On effectue un appel système (mknod/mkfifo) pour créer une entrée spéciale dans le système de fichiers.
    // Contrairement à un fichier classique, les données ne sont pas écrites sur le disque dur,
    // mais gérées dans un buffer en mémoire noyau. 0666 définit les permissions (rw-rw-rw-).
    mkfifo("/tmp/pipe_prod", 0666); 
    
    // Ouverture en lecture NON BLOQUANTE (TP 2.2)
    // Cela permet de ne pas bloquer le producteur si le communicant ne parle pas.
    // On demande au noyau un descripteur de fichier (fd).
    // O_NONBLOCK est crucial ici : par défaut, open() sur un tube bloque tant qu'il n'y a pas d'écrivain en face.
    // Avec O_NONBLOCK, l'appel retourne immédiatement même si personne n'écrit dans le tube.
    int fd_comm = open("/tmp/pipe_prod", O_RDONLY | O_NONBLOCK); 
    char buffer_comm[128];

    while(1) { 
        // On prépare le message (meme message pour producteur et consommateur)
        // On écrit temporairement dans un buffer avant de le mettre en mémoire partagée
        char buffer_temp[100];
        // On utilise sprintf pour formater des données (int) en chaîne de caractères (char*)
        // et les écrire dans la zone mémoire allouée à buffer_temp.
        sprintf(buffer_temp, "Projet Systeme", mp->in);
        
        // On effectue une opération atomique de décrémentation sur le sémaphore s1 (places libres).
        // Si s1 > 0, on décrémente et on continue.
        // Si s1 == 0, le noyau bloque ce thread (état WAITING) et le retire de la file d'exécution du CPU.
        // Il ne sera réveillé que lorsqu'un sem_post sera effectué ailleurs.
        sem_wait(&mp->s1); // Si s1=0 (pas de place vide), on attend
        
        // ECOUTE DU COMMUNICANT / Producteur
        // On demande au noyau de lire jusqu'à 128 octets depuis le descripteur fd_comm.
        // Comme le fichier est ouvert en NONBLOCK, si le tube est vide, read retourne -1 (erreur EAGAIN)
        // au lieu de bloquer le thread, ce qui permet au producteur de continuer son travail.
        int lu = read(fd_comm, buffer_comm, 128);
        
        if (lu > 0) {
            buffer_comm[lu] = '\0'; // Sécurité
            
            // On compare byte par byte la chaîne reçue avec "stop".
            if (strcmp(buffer_comm, "stop") == 0) {
                printf("[Producteur] Ordre STOP reçu. Arrêt.\n");
                exit(0);
            } else {
                // On remplace le message généré par celui du communicant
                printf("[Producteur] Remplacement du message par : '%s'\n", buffer_comm);
                
                // On copie le message du communicant dans le buffer qui sera envoyé
                // On copie les octets de la source vers la destination jusqu'à rencontrer le caractère nul '\0'.
                strcpy(buffer_temp, buffer_comm); 
            }
        }

        // On copie le string dans la mémoire partagée
        strcpy(mp->messages[mp->in], buffer_temp); 
        
        printf("[Producteur: thread_sigint] J'ai écrit le message '%s' dans l'emplacement %d\n", buffer_temp, mp->in);

        mp->in = (mp->in + 1) % N; // Gestion circulaire de l'index

        // On incrémente le sémaphore s2 (items disponibles).
        // Si des threads (consommateurs) étaient bloqués sur sem_wait(&s2), le noyau en réveille un
        // en le remettant dans l'état READY pour que le scheduler puisse lui donner du temps CPU.
        sem_post(&mp->s2); // On signale qu'il y a un message (s2++)
        
        // On demande au noyau de suspendre l'exécution de ce thread pour au moins 1 seconde.
        // Le thread passe en état SLEEPING et ne consomme pas de CPU pendant ce temps.
        sleep(1); // Pause par précaution
    }
    // On termine l'exécution de ce thread spécifique sans tuer tout le processus.
    // La pile du thread est libérée.
    pthread_exit(NULL); // Fin du thread
}

// Fonction du CONSOMMATEUR (équivalent du else)
void *consommateur(void *arg) {
    info_partagee *mp = (info_partagee *)arg;

    // SETUP COMMUNICANT CONSOMMATEUR / Consommateur
    // Le consommateur s'assure que son tube d'écoute existe (Slide 74)
    // On fait un appel système pour créer le fichier FIFO spécial dans /tmp.
    mkfifo("/tmp/pipe_cons", 0666);
    
    // Le descripteur est ouvert avec O_NONBLOCK (TP 2.2)
    // Ainsi, le consommateur ne bloque pas s'il n'y a pas de message du communicant
    // On ouvre le tube sans bloquer l'exécution, même si aucun écrivain n'est connecté.
    int fd_comm_cons = open("/tmp/pipe_cons", O_RDONLY | O_NONBLOCK);
    char buffer_cons[128];

    while(1) { 
        
        // ECOUTE DU COMMUNICANT / Consommateur
        // Le consommateur vérifie s'il a reçu un ordre
        // On tente de lire dans le tube. Grâce à O_NONBLOCK, si le tube est vide,
        // read retourne immédiatement -1 ou 0 au lieu de mettre le thread en attente.
        int lu = read(fd_comm_cons, buffer_cons, 128);
        
        if (lu > 0) {
            buffer_cons[lu] = '\0'; // Sécurité chaîne C
            
            if (strcmp(buffer_cons, "stop") == 0) {
                printf("\n[Consommateur] Ordre STOP reçu. Arrêt des opérations.\n");
                
                // On tue le fils pour ne pas laisser de processus orphelin
                // kill(0, SIGKILL) envoie le signal à tout le groupe de processus
                // On envoie le signal SIGKILL (9) à tous les processus du groupe (pid=0).
                // C'est un appel système radical qui force l'arrêt immédiat sans nettoyage possible par l'application.
                kill(0, SIGKILL); 
                exit(0);
            } else {
                // Si ce n'est pas stop, c'est un message à afficher (Consigne : "c [string]")
                printf("\t[Consommateur] MESSAGE DU COMMUNICANT : %s\n", buffer_cons);
            }
        }

        // On décrémente s2. Si s2 == 0 (pas de message à lire), le noyau bloque ce thread.
        // C'est ici que la synchronisation opère : le consommateur ne tourne pas en boucle vide (busy waiting),
        // il dort réellement jusqu'à ce que le producteur fasse un sem_post.
        sem_wait(&mp->s2); // Si s2=0 (pas de message), on attend

        // On lit la valeur (chaine de caractères)
        // On affiche directement le contenu de la case mémoire
        printf("[Consommateur: thread_sigint] J'ai lu le message '%s'à l'emplacement %d\n", mp->messages[mp->out], mp->out);

        mp->out = (mp->out + 1) % N; // Gestion circulaire

        // On incrémente s1 pour signaler qu'une case du buffer est libre.
        // Si le producteur dormait sur sem_wait(&s1), il est réveillé.
        sem_post(&mp->s1); // On signale qu'une place s'est libérée (s1++)
    }
    pthread_exit(NULL); // Fin du thread
}

int main() {
    // On sauvegarde l'ID du main dès le début
    // On récupère l'ID du thread main pour pouvoir le distinguer des threads ouvriers plus tard.
    thread_principal_id = pthread_self();

    // On associe le signal SIGINT (Ctrl+C) à notre fonction
    // On modifie la table des gestionnaires de signaux du processus.
    // Désormais, si le noyau reçoit une interruption clavier (CTRL+C), il suspendra l'exécution normale
    // et sautera à la fonction 'interception_signal'.
    signal(SIGINT, interception_signal);

    info_partagee *mp = &donnee_partagee;
    mp->in = 0;
    mp->out = 0;

    // [difference avec le fork] Initialisation Sémaphore (Le paramètre '0')
    // Dans le fork, on mettait '1' (partagé entre processus).
    // Ici on met '0' pour dire "partagé entre threads du même processus".
    sem_init(&mp->s1, 0, N); 
    sem_init(&mp->s2, 0, 0);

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

    // Le main attend ici. Si on fais CTRL+C pendant l'exécution :
    // - Soit le main l'intercepte (souvent le cas lors du join)
    // - Soit un des threads l'intercepte (si le main est occupé ailleurs ou selon l'OS)
    // On suspend le thread principal jusqu'à ce que 'thread_prod' se termine (via pthread_exit ou return).
    // Comme les boucles sont infinies, le main restera bloqué ici indéfiniment sauf signal.
    pthread_join(thread_prod, NULL);
    pthread_join(thread_cons, NULL);

    // On détruit les sémaphores pour libérer les ressources système associées.
    sem_destroy(&mp->s1);
    sem_destroy(&mp->s2);
    
    return 0;
}