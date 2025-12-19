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


// Noms pour identifier les ressources (Obligatoire car les processus sont séparés)
// Contrairement aux threads ou à fork() où la mémoire est héritée, ici les processus sont indépendants.
// On définit donc des "clés" uniques (sous forme de chaînes commençant par '/') pour que les deux programmes
// puissent se donner rendez-vous sur la même ressource physique gérée par le noyau.
// Ces noms correspondent à des fichiers virtuels créés dans /dev/shm/ (mémoire) et /dev/sem/ (sémaphores).
#define SHM_NAME "/memoire_partagee_projet"
#define SEM_S1_NAME "/sem_vide_s1" 
#define SEM_S2_NAME "/sem_plein_s2"

//Structure qui va définir l'info partagée
typedef struct {
    char messages[N][128]; //on se restreint à un tableau de 10 entier 
    int in; //indice ou le producteur va écrire
    int out; //indicé ou le consommateur va lire
    int arret; //nouveau flag pour signaler l'arrêt aux 2 processus
} info_partagee;

// VARIABLES GLOBALES (Pour être accessibles dans la routine)
info_partagee *mp;
sem_t *s1;
sem_t *s2;

// Routine exécutée quand on reçoit SIGINT (Ctrl+C)
void routine_producteur(int code) {
    printf("\nProducteur: SIGINT reçu, je préviens le consommateur et je quitte !\n");
    
    // On met le flag d'arrêt à 1 pour l'autre processus
    if (mp != NULL) mp->arret = 1;

    // IMPORTANT : On débloque les sémaphores pour réveiller le consommateur s'il dort
    if (s2 != NULL) sem_post(s2); 
    if (s1 != NULL) sem_post(s1);

    exit(0); // On termine le processus
}

int main(){
    //Configuration du signal comme dans le cours
    struct sigaction sig;
    sig.sa_handler = routine_producteur;
    sigaction(SIGINT, &sig, NULL);

    // [difference avec fork] shm_open au lieu de mmap(ANONYMOUS)
    // Dans le fork, le fils héritait de la mémoire du père.
    // Ici, les terminaux ne se connaissent pas. Ils doivent utiliser un NOM ("/memoire...")
    // pour se retrouver dans la RAM du système (/dev/shm).
    int fd = shm_open(SHM_NAME, O_RDWR, 0644);
    if (fd == -1) { 
        perror("Erreur shm_open"); 
        exit(1); 
    }

    //On définit la taille de la zone mémoire
    if (ftruncate(fd, sizeof(info_partagee)) == -1) { perror("ftruncate"); exit(1); }

    //On utilise une mmap pour avoir une zone mémoire partagée
    mp = mmap(NULL, sizeof(info_partagee), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0); //"mp" pour "memoire partagée"

    if (mp == MAP_FAILED) { //On teste si l'appel à mmap a échoué.
        perror("Erreur lors de l'appel mmap"); 
        exit(1); 
    }
    close(fd); //On peut fermer le descripteur

    //On initialise ensuite les indices à 0
    mp->in=0;
    mp->out=0;
    mp->arret = 0; // On initialise l'arrêt à 0

    // [difference avec le fork] sem_open au lieu de sem_init
    // On ne peut pas initialiser une variable mémoire (sem_init) car l'autre processus 
    // ne peut pas lire notre adresse mémoire.
    // On doit ouvrir un fichier sémaphore nommé via le système.
    s1 = sem_open(SEM_S1_NAME, O_CREAT, 0644, N); //On initialise s1 à N car les 10 emplacement de la file sont vides 
    s2 = sem_open(SEM_S2_NAME, O_CREAT, 0644, 0); //On initialise après s2 à 0 car la file est vide au départ (0 place pleine)

    if (s1 == SEM_FAILED || s2 == SEM_FAILED) { perror("Erreur sem_open"); exit(1); }

    srand(time(NULL) ^ getpid()); //Pour l'aléatoire

    // SETUP COMMUNICANT / Producteur
    // Le producteur crée le tube nommé (Slide 74)
    mkfifo("/tmp/pipe_prod", 0666); 
    
    // Ouverture en lecture NON BLOQUANTE (TP 2.2)
    // Cela permet de ne pas bloquer le producteur si le communicant ne parle pas.
    int fd_comm = open("/tmp/pipe_prod", O_RDONLY | O_NONBLOCK);
    char buffer_comm[128];

    //Process producteur
    while(1){ 

        // On prépare un message par défaut dans un buffer temporaire
        char buffer_temp[128];
        sprintf(buffer_temp, "Projet Systeme", mp->in);
        
        // Avant d'attendre, on regarde si l'autre a demandé l'arrêt
        if (mp->arret == 1) {
            printf("Producteur: L'autre processus a quitté via Ctrl+C. Je m'arrête.\n");
            break;
        }

        int x = rand() % 100; //On se genere ici un entier entre 0 et 99
        sem_wait(s1); //Si s1=0, le producteur dort jusqu'à qu'une place se libere dans la file
        
        // ECOUTE DU COMMUNICANT / Producteur
        int lu = read(fd_comm, buffer_comm, 128);
        
        if (lu > 0) {
            buffer_comm[lu] = '\0'; // Sécurité
            
            if (strcmp(buffer_comm, "stop") == 0) {
                printf("[Producteur] Ordre STOP reçu. Arrêt.\n");
                break;
            } else {
                // On remplace le message généré par celui du communicant
                printf("[Producteur] Remplacement du message par : '%s'\n", buffer_comm);
                
                // On copie le message du communicant dans le buffer qui sera envoyé
                strcpy(buffer_temp, buffer_comm); 
            }
        }

        // Après le réveil, on vérifie si on a été réveillé pour quitter
        if (mp->arret == 1) break;

        strcpy(mp->messages[mp->in], buffer_temp);
        printf("[Producteur] J'ai écrit le message '%s' à l'emplacement %d\n", mp->messages[mp->in], mp->in);
        

        mp->in=(mp->in + 1) % N; //On incrémente l'indice du tableau d'un 1 sans jamais sortir du tableau
                                 // de taille N, lorsqu'on dépasse le dernier élément, on revient à la premiere position
        sem_post(s2); //On incrémente le compteur de message, et on réveille le consommateur s'il dormait
        
        sleep(1); //On fait dormir le producteur 1 sec par précaution
    }

    // On laisse l'appel système return 0 faire le ménage local (le noyau ferme automatiquement 
    // les descripteurs et libère la RAM virtuelle du processus).
    // On délègue la responsabilité du nettoyage global (unlink) au processus Consommateur.
    // Raison : Ces fonctions détruisent les noms dans le système de fichiers (/dev/shm).
    // Si on les appelle alors que le Consommateur est encore connecté, on risque de couper l'accès
    // brutalement et de causer des erreurs chez lui.
    
    printf("[Producteur] Terminé.\n");
    return 0;
}
