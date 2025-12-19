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
    int messages[N]; //on se restreint à un tableau de 10 entier 
    int in; //indice ou le producteur va écrire
    int out; //indicé ou le consommateur va lire
} info_partagee;

int main(){

    //On utilise shm_open pour créer une zone mémoire nommée (au lieu de MAP_ANONYMOUS du fork)
    // On demande au noyau de créer (O_CREAT) un objet mémoire partagée POSIX persistant.
    // L'objet est identifié par le chemin "/memoire_partagee_projet" dans le système de fichiers virtuel (/dev/shm).
    int fd = shm_open(SHM_NAME, O_CREAT | O_RDWR, 0644);
    if (fd == -1) { perror("Erreur shm_open"); exit(1); }

    //On définit la taille de la zone mémoire
    // On appelle ftruncate pour forcer la taille de cet objet mémoire à correspondre exactement à la structure.
    // Sans cela, la taille par défaut serait 0, rendant tout accès impossible.
    if (ftruncate(fd, sizeof(info_partagee)) == -1) { perror("ftruncate"); exit(1); }

    //On utilise une mmap pour avoir une zone mémoire partagée
    // On demande au système de mapper (projeter) le fichier fd dans la RAM virtuelle de ce processus.
    // On obtient un pointeur 'mp'. Ecrire dans mp écrit désormais directement dans la mémoire partagée.
    info_partagee *mp = mmap(NULL, sizeof(info_partagee), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0); //"mp" pour "memoire partagée"

    if (mp == MAP_FAILED) { //On teste si l'appel à mmap a échoué.
        perror("Erreur lors de l'appel mmap"); 
        exit(1); 
    }
    // On ferme le descripteur de fichier. Le mapping mémoire reste actif tant qu'on ne fait pas munmap.
    close(fd); //On peut fermer le descripteur

    //On initialise ensuite les indices à 0
    // On écrit directement dans la zone partagée. Ces valeurs seront visibles par le consommateur.
    mp->in=0;
    mp->out=0;

    //On initialise ensuite les sémaphores avec la fonction sem_open (version nommée de sem_init)
    // On demande au noyau de créer deux sémaphores nommés.
    // Ils permettent de synchroniser des processus qui ne partagent pas le même espace mémoire (contrairement aux threads).
    sem_t *s1 = sem_open(SEM_S1_NAME, O_CREAT, 0644, N); //On initialise s1 à N car les 10 emplacement de la file sont vides 
    sem_t *s2 = sem_open(SEM_S2_NAME, O_CREAT, 0644, 0); //On initialise après s2 à 0 car la file est vide au départ (0 place pleine)

    if (s1 == SEM_FAILED || s2 == SEM_FAILED) { perror("Erreur sem_open"); exit(1); }

    // On initialise le générateur aléatoire avec l'heure et le PID pour garantir une séquence unique.
    srand(time(NULL) ^ getpid()); //Pour l'aléatoire

    // SETUP COMMUNIQUANT: prépare le tube FIFO et le buffer pour recevoir des messages externes
    // Le producteur crée le tube nommé (Slide 74)
    // On crée un fichier spécial FIFO dans /tmp pour communiquer avec le programme externe 'communicant'.
    mkfifo("/tmp/pipe_prod", 0666); 
    
    // Ouverture en lecture NON BLOQUANTE (TP 2.2)
    // Cela permet de ne pas bloquer le producteur si le communicant ne parle pas.
    // On ouvre le tube avec le flag O_NONBLOCK.
    // Si personne n'écrit dans le tube, l'appel read retournera immédiatement -1 au lieu de bloquer le processus.
    int fd_comm = open("/tmp/pipe_prod", O_RDONLY | O_NONBLOCK); 
    char buffer_comm[128];

    //Process producteur
    while(1){ //On créer 20 nombres à travers une boucle for (le producteur produit 20 entiers)

        int x = rand() % 100; //On se genere ici un entier entre 0 et 99
        
        // On effectue une opération atomique de décrémentation sur s1.
        // Si s1 == 0 (plus de place), le noyau suspend l'exécution de ce processus (état SLEEPING).
        sem_wait(s1); //Si s1=0, le producteur dort jusqu'à qu'une place se libere dans la file

        // ECOUTE DU COMMUNICANT / Producteur
        // Le programme tente de lire. Renvoie -1 immédiatement si vide (grâce à O_NONBLOCK)
        int lu = read(fd_comm, buffer_comm, 128);
        
        if (lu > 0) {
            buffer_comm[lu] = '\0'; // On termine la chaîne proprement
            
            // Gestion de l'arrêt
            if (strcmp(buffer_comm, "stop") == 0) {
                printf("[Producteur] Ordre STOP reçu. Arrêt immédiat.\n");
                break;
            } else {
                // Conversion de la chaîne reçue en entier pour l'injecter
                int val = atoi(buffer_comm);
                printf("[Producteur] Valeur reçue du communicant : %d\n", val);
                
                // On écrase la valeur aléatoire par celle du communicant
                x = val; 
            }
        }       
    
        // On écrit l'entier directement dans la mémoire partagée mappée.
        // C'est bien plus rapide qu'un pipe ou un socket car c'est juste une copie mémoire.
        mp->messages[mp->in]=x; //On met le nombre x généré à l'indice "mp->in" 
        
        printf("[Producteur: prod_int] J'ai écrit le nombre %d dans l'emplacement %d\n", x, mp->in);

        mp->in=(mp->in + 1) % N; //On incrémente l'indice du tableau d'un 1 sans jamais sortir du tableau
                                 // de taille N, lorsqu'on dépasse le dernier élément, on revient à la premiere position
        
        // On incrémente s2 pour signaler qu'un nouvel item est disponible.
        // Si le consommateur dort (attend sur s2), le noyau le réveille immédiatement.
        sem_post(s2); //On incrémente le compteur de message, et on réveille le consommateur s'il dormait
        
        // On demande au noyau de suspendre le processus pour 1 seconde.
        sleep(1); //On fait dormir le producteur 1 sec par précaution
    }
    
    // On choisit délibérément de NE PAS effectuer de shm_unlink ou sem_unlink ici.
    // Raison technique : Ces fonctions détruisent les noms dans le système de fichiers (/dev/shm).
    // Si on les appelle alors que le Consommateur est encore connecté, on risque de couper l'accès
    // brutalement et de causer des erreurs chez lui.
    
    // On laisse l'appel système return 0 faire le ménage local (le noyau ferme automatiquement 
    // les descripteurs et libère la RAM virtuelle du processus).
    // On délègue la responsabilité du nettoyage global (unlink) au processus Consommateur.

    printf("[Producteur] Terminé");
    return 0;
}
