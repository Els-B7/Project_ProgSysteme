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

// Structure qui va définir l'info partagée par le producteur au consommateur
// File circulaire synchronisée par deux sémaphores classiques producteur/consommateur
typedef struct {
    int messages[N]; //on se restreint à un tableau de 10 entier 
    int in; //indice ou le producteur va écrire
    int out; //indice ou le consommateur va lire
    //Nos 2 sémaphores s1 et s2:
    sem_t s1; //Semaphore pour les emplacements vides = nb cases libres
    sem_t s2; //Semaphore pour les emplacements pleins = nb cases pleines
}info_partagee;

//Maintenant on va se baser sur l'explication proposée dans le cours
//On initialise le nombre de message qu'on peut mettre en mémoire
//et qui servira de blocage pour le producteur lorsqu'il passera à 0,
//et l'autre qu'on initialise à 0 et qui servira de blocage pour le consommateur.

int main(){

    //On utilise une mmap pour avoir une zone mémoire partagée anonyme entre le processus fils et le pere
    info_partagee *mp = mmap(NULL, sizeof(info_partagee),PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0); //"mp" pour "memoire partagée", plus facile à retenir

    //Explication du cours pour la mmap:
    //La zone mémoire ou sera placé le mappage (NULL= o laise le noyau le faire).
    //La taille de la zone mémoire
    //La protection d'accès (lecture, écriture, exécution) avec les drapeaux (flags) PROT_NONE, PROT_READ, PROT WRITE
    //Ces flags servent à savoir s'il s'agit d'une protection privée ou partagée.
    //Ici avec le MAP_ANONYMOUS on a pas besoin de spécifier de descripteur (-1) ou d'offset (0) car 
    //ce ne sera pas un fichier courant qui sera mappé. A la place, on aura un grand espace mémoire rempli de 0.*
    //Enfin, avec MAP_SHARED, on permet aux autres processus mappant la même région d'avoir le même mappage. 
    //Dans ce cas précis ça permet au producteur et au consommateur d'avoir accès à un espace mémoire en commun et modifiable.

    if (mp == MAP_FAILED) { //On teste si l'appel à mmap a échoué. Par exemple mémoire insuffisante, fichier invalide,...
        perror("Erreur lors de l'appel mmap"); 
        exit(1); //On termine le programme avec un code erreur
    }

    //On initialise ensuite les indices à 0 pour commencer à se déplacer depuis le début du tableau
    mp->in=0;
    mp->out=0;

    //On initialise ensuite les sémaphores avec la fonction sem_init
    // pshared = 1 sémaphore partagé entre processus
    sem_init(&mp->s1, 1, N); //On initialise s1 à N car les 10 emplacement de la file sont vides 
    sem_init(&mp->s2, 1, 0); //On initialise après s2 à 0 car la file est vide au départ (0 place pleine)

    if (fork()==0){ // Process fils (le producteur)
        
        // SETUP COMMUNIQUANT: prépare le tube FIFO et le buffer pour recevoir des messages externes
        // Le producteur crée le tube nommé (Slide 74)
        mkfifo("/tmp/pipe_prod", 0666); //mkfifo crée un fichier spécial sur le disque dur, c'est pas un fichier texte c'est un tube
        //0666 permet à tout le monde de lire et écrire dans le FIFO
        
        // Ouverture en lecture NON BLOQUANTE (TP 2.2)
        // Cela permet de ne pas bloquer le producteur si le communicant ne parle pas.
        int fd_comm = open("/tmp/pipe_prod", O_RDONLY | O_NONBLOCK); //On ouvre le dit fichier crée par mkfifo
        //O_RDONLY signifie qu'on ouvre ce tube uniquement pour lire ce qu'il y a dedans
        //O_NONBLOCK pour spécifier que l'ouverture est instantanée, si le tube est vide le programme ne s'arrete pas il continue
        //Sans ça le programme s'arreterait à  open tant que le tube n'est pas ouvert
        char buffer_comm[128];

        while(1){ // Boucle infinie : le fils produit tant qu'on ne lui dit pas stop

            int x = rand() % 100; //On se genere ici un entier entre 0 et 99
            sem_wait(&mp->s1); //Si s1=0, le fils dort jusqu'à qu'une place se libere dans la file
            
            // ECOUTE DU COMMUNICANT / Producteur
            // Le programme tente de lire. Renvoie -1 immédiatement si vide (grâce à O_NONBLOCK)
            int lu = read(fd_comm, buffer_comm, 128);
            
            if (lu > 0) { // Il y a un message.
                buffer_comm[lu] = '\0'; // On termine la chaîne proprement
                
                // Gestion de l'arrêt
                if (strcmp(buffer_comm, "stop") == 0) { //compare buffer_comm et "stop", renvoie 0 si elles sont identiques
                    printf("[Producteur] Ordre STOP reçu. Arrêt immédiat.\n");
                    exit(0); //le fils quitte
                } else {
                    // Conversion de la chaîne reçue en entier pour l'injecter
                    int val = atoi(buffer_comm);
                    printf("[Producteur] Valeur reçue du communicant : %d\n", val);
                    
                    // On écrase la valeur aléatoire par celle du communicant
                    x = val; 
                }
            }

            mp->messages[mp->in]=x; //On met le nombre x généré à l'indice "mp->in" 
            
            printf("[Producteur: fork_int] J'ai écrit le nombre %d dans l'emplacement %d\n", x, mp->in);

            mp->in=(mp->in + 1) % N; //On incrémente l'indice du tableau d'un 1 sans jamais sortir du tableau
                                     // de taille N, lorsqu'on dépasse le dernier élément, on revient à la premiere position
            sem_post(&mp->s2); //On incrémente le compteur de message, et on réveille le père s'il dormait
            
            sleep(1); //On fait dormir le fils 1 sec par précaution
        }
        exit(0); //Le fils s'arrete ici

    }
    else{ // Process pere (le consommateur)

        // SETUP COMMUNICANT / CONSOMMATEUR 
        // Le consommateur s'assure que son tube d'écoute existe (Slide 74)
        mkfifo("/tmp/pipe_cons", 0666);

        // Le descripteur est ouvert avec O_NONBLOCK (TP 2.2)
        // Ainsi, le consommateur ne bloque pas s'il n'y a pas de message du communicant
        int fd_comm = open("/tmp/pipe_cons", O_RDONLY | O_NONBLOCK);
        char buffer_comm[128];

        while(1){ // Boucle infinie : le pere consomme tant qu'on ne lui dit pas stop

            // ECOUTE DU COMMUNICANT / Consommateur-
            // Le consommateur vérifie s'il a reçu un ordre
            int lu = read(fd_comm, buffer_comm, 128);
            
            if (lu > 0) {
                buffer_comm[lu] = '\0'; // Sécurité chaîne C
                
                if (strcmp(buffer_comm, "stop") == 0) {
                    printf("\n[Consommateur] Ordre STOP reçu. Arrêt des opérations.\n");
                    
                    // On tue le fils pour ne pas laisser de processus orphelin
                    // kill() envoie le signal à un ou plusieurs processus
                    // kill(0, SIGKILL) envoie le signal à TOUS les processus du même groupe
                    // SIGKILL force l’arrêt immédiat d’un processus, sans lui laisser la possibilité de se nettoyer.
                    kill(0, SIGKILL); 
                    exit(0);
                } else {
                    // Si ce n'est pas stop, c'est un message à afficher (Consigne : "c [string]")
                    printf("[Consommateur] MESSAGE DU COMMUNICANT : %s\n", buffer_comm);
                }
            }

            sem_wait(&mp->s2); //On décremente cette fois s2. Si s2 vaut 0 alors la file est vide donc le pere se bloque car il n'a plus rien à consommer

            int y = mp->messages[mp->out]; //On va chercher dans la mmap la valeur que le consommateur(le pere) va lire à l'indice "out"

            printf("[Consommateur: fork_int] J'ai lu le nombre %d dans l'emplacement %d\n", y, mp->out);

            mp->out=(mp->out +1)%N; //De meme que précedemment on se déplace dans la file et on revient au départ après etre arrivé au bout avec %N

            sem_post(&mp->s1); //On incrémente s1 qui correspond au nombre d'emplacements vides
                               //Et on réveille le fils s'il dormait
        }

        wait(NULL); //Le pere attend que le fils ait finit, on évite la création de processus zombies

        //Ici on a alloué une mémoire partagée avec une mmap, on oublie juste pas de détruire le sémaphore 
        //Puis de désaouller cette dite mémoire partagée avec munmap pour libérer la mémoire courante, l'équivalent d'un "free()" on peutdire
        sem_destroy(&mp->s1);
        sem_destroy(&mp->s2);
        munmap(mp, sizeof(info_partagee));
    }
    return 0;

}
