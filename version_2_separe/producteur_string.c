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
    char messages[N][128]; //on se restreint à un tableau de 128 caracteres par mot et N=10 pour le nombre de "compartiments"
    int in; //indice ou le producteur va écrire
    int out; //indicé ou le consommateur va lire
    // Note: Dans la version séparée, les sémaphores sont gérés via des pointeurs locaux (sem_open)
} info_partagee;

int main(){

    //On utilise shm_open pour créer une zone mémoire nommée (au lieu de MAP_ANONYMOUS du fork)
    //Explication du cours : shm_open crée un objet mémoire partagée POSIX
    // On demande au noyau de créer (O_CREAT) ou d'ouvrir un objet mémoire partagée identifié par un nom unique.
    // Contrairement à malloc qui alloue sur le tas du processus, cet objet existe dans le système globalement.
    int fd = shm_open(SHM_NAME, O_CREAT | O_RDWR, 0644);
    if (fd == -1) { perror("Erreur shm_open"); exit(1); }

    //La taille de la zone mémoire
    // On appelle ftruncate pour définir la taille physique de l'objet mémoire partagée.
    // Le système alloue l'espace nécessaire pour contenir exactement la structure info_partagee.
    if (ftruncate(fd, sizeof(info_partagee)) == -1) { perror("ftruncate"); exit(1); }

    //On utilise une mmap pour avoir une zone mémoire partagée
    // On demande au noyau de projeter (mapper) l'objet mémoire partagée dans l'espace d'adressage virtuel de ce processus.
    // Cela nous donne un pointeur local 'mp'. Toute écriture via ce pointeur sera répercutée dans la mémoire partagée.
    info_partagee *mp = mmap(NULL, sizeof(info_partagee), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0); //"mp" pour "memoire partagée"

    //Ici avec MAP_SHARED, on permet aux autres processus mappant la même région d'avoir le même mappage.
    if (mp == MAP_FAILED) { //On teste si l'appel à mmap a échoué.
        perror("Erreur lors de l'appel mmap"); 
        exit(1); //On termine le programme avec un code erreur
    }
    // On demande au système de fermer le descripteur de fichier car le mapping mémoire est établi.
    // Cela ne détruit pas la mémoire partagée, cela libère juste le handle 'fd' dans ce processus.
    close(fd); //On peut fermer le descripteur

    //On initialise ensuite les indices à 0
    // On écrit directement dans la zone mappée. Cette initialisation sera visible par le processus consommateur.
    mp->in=0;
    mp->out=0;

    //On initialise ensuite les sémaphores avec la fonction sem_open (version nommée de sem_init)
    // On demande au noyau d'ouvrir les sémaphores nommés.
    // Contrairement à sem_init (pour threads), sem_open permet de synchroniser des processus distincts via le système de fichiers virtuel.
    sem_t *s1 = sem_open(SEM_S1_NAME, O_CREAT, 0644, N); //On initialise s1 à N car les 10 emplacement de la file sont vides 
    sem_t *s2 = sem_open(SEM_S2_NAME, O_CREAT, 0644, 0); //On initialise après s2 à 0 car la file est vide au départ (0 place pleine)

    if (s1 == SEM_FAILED || s2 == SEM_FAILED) { perror("Erreur sem_open"); exit(1); }

    // SETUP COMMUNICANT / Producteur
    // Le producteur crée le tube nommé (Slide 74)
    // On effectue un appel système pour créer un noeud spécial FIFO dans le système de fichiers.
    mkfifo("/tmp/pipe_prod", 0666); 
    
    // Ouverture en lecture NON BLOQUANTE (TP 2.2)
    // Cela permet de ne pas bloquer le producteur si le communicant ne parle pas.
    // On ouvre le tube. Le flag O_NONBLOCK instruit le noyau de faire retourner read immédiatement
    // si le tube est vide, au lieu de mettre le processus en attente (état SLEEPING).
    int fd_comm = open("/tmp/pipe_prod", O_RDONLY | O_NONBLOCK); 
    char buffer_comm[128];

    //Process producteur
    while(1){ 

        // On prépare un message par défaut dans un buffer temporaire
        char buffer_temp[128];
        // On formate une chaîne de caractères dans la mémoire locale (pile) du processus.
        sprintf(buffer_temp, "Message_Automatique_%d", mp->in);

        // On décrémente le sémaphore s1.
        // Si s1 == 0 (plus de place), le noyau suspend l'exécution de ce processus
        // et le place dans une file d'attente jusqu'à ce que s1 soit incrémenté par un consommateur.
        sem_wait(s1); //Si s1=0, le producteur dort jusqu'à qu'une place se libere dans la file
        
        // ECOUTE DU COMMUNICANT / Producteur
        // On tente de lire dans le tube.
        // Grâce à O_NONBLOCK, l'appel système ne bloque pas le CPU si aucune donnée n'est présente.
        int lu = read(fd_comm, buffer_comm, 128);
        
        if (lu > 0) {
            buffer_comm[lu] = '\0'; // Sécurité
            
            // On compare le contenu de la mémoire reçue avec la chaîne "stop".
            if (strcmp(buffer_comm, "stop") == 0) {
                printf("[Producteur] Ordre STOP reçu. Arrêt.\n");
                break;
            } else {
                // On remplace le message généré par celui du communicant
                printf("[Producteur] Remplacement du message par : '%s'\n", buffer_comm);
                
                // On copie le message du communicant dans le buffer qui sera envoyé
                // On déplace les octets de buffer_comm vers buffer_temp en mémoire locale.
                strcpy(buffer_temp, buffer_comm); 
            }
        }

        //On utilise strcpy pour copier une chaine de caractere à l'emplacement mp->in
        // On effectue la copie mémoire de la pile locale vers la zone de mémoire partagée (mappée).
        // C'est à cet instant précis que la donnée devient accessible potentiellement au consommateur.
        strcpy(mp->messages[mp->in], "Projet Systeme");

        
        printf("Producteur: J'ai écrit le message à l'emplacement %d\n", mp->in);

        mp->in = (mp->in + 1) % N; //On incrémente l'indice du tableau d'un 1 sans jamais sortir du tableau
                                   // de taille N, lorsqu'on dépasse le dernier élément, on revient à la premiere position
        
        // On incrémente le sémaphore s2.
        // Le noyau vérifie si un processus consommateur attend sur ce sémaphore.
        // Si oui, il le réveille (passe de l'état BLOCKED à READY) pour qu'il puisse traiter le message.
        sem_post(s2); //On incrémente le compteur de message, et on réveille le consommateur s'il dormait
        
        // On demande au noyau de suspendre ce processus pendant 1 seconde (changement de contexte volontaire).
        sleep(1); //On fait dormir le producteur 1 sec par précaution
    }

    // On laisse l'appel système return 0 faire le ménage local (le noyau ferme automatiquement 
    // les descripteurs et libère la RAM virtuelle du processus).
    // On délègue la responsabilité du nettoyage global (unlink) au processus Consommateur.
    // Raison : Ces fonctions détruisent les noms dans le système de fichiers (/dev/shm).
    // Si on les appelle alors que le Consommateur est encore connecté, on risque de couper l'accès
    // brutalement et de causer des erreurs chez lui.

    printf("[Producteur] Terminé");
    return 0;
}
