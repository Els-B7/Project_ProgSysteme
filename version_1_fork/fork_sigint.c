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

#define N 10 //le nombre de message de la file, qu'on va utiliser dans le tableau

//Structure qui va définir l'info partagée par le producteur au consommateur
typedef struct {
    char messages[N][128]; //on se restreint à un tableau de 128 caracteres par mot et N=10 pour le nombre de "compartiments" 
                           //C'est à dire qu'on a l'espace pour 10 mots de 128 caracteres max pour la file.
    int in; //indice ou le producteur va écrire
    int out; //indicé ou le consommateur va lire
    //Nos 2 sémaphores s1 et s2:
    sem_t s1; //Semaphore pour les emplacements vides
    sem_t s2; //Semaphore pour les emplacements pleins
} info_partagee;


//En s'inspirant du SIGUSR1 du TP on va utiliser 2 routines qui seront exécutés en cas de réception du SIGINT (ctrl+C) et associer le signal à ces routines avec sigaction

void routine_pere(int code) { //Routine exécutée quand le père reçoit SIGINT
    printf("Père: SIGINT reçu, je quitte !\n");
    exit(0); //On termine le père immédiatement car il a reçu le SIGINT
}

void routine_fils(int code) { //Routine exécutée quand le fils reçoit SIGINT
    printf("Fils: SIGINT reçu, je quitte !\n");
    exit(0); //On termine le fils immédiatement car il a reçu le SIGINT
}

//Maintenant on va se baser sur l'explication proposée dans le cours
//On initialise le nombre de message qu'on peut mettre en mémoire
//et qui servira de blocage pour le producteur lorsqu'il passera à 0,
//et l'autre qu'on initialise à 0 et qui servira de blocage pour le consommateur.

int main(){

    //On utilise une mmap pour avoir une zone mémoire partagée anonyme entre le processus fils et le pere
    info_partagee *mp = mmap(NULL, sizeof(info_partagee), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0); //"mp" pour "memoire partagée", plus facile à retenir

    //Explication du cours pour la mmap:
    //La sone mémoire ou sera placé le mappage (NULL= o laise le noyau le faire).
    //La taille de la zone mémoire
    //La protection d'accès (lecture, écriture, exécution) avec les drapeaux (flags) PROT_NONE, PROT_READ, PROT WRITE
    //Ces flags servent à savoir s'il s'agit d'une protection privée ou partagée.
    //Ici avec le MAP_ANONYMOUS on a pas besoin de spécifier de descripteur (-1) ou d'offset (0) car 
    //ce ne sera pas un fichier courant qui sera mappé. A la place, on aura un grand espace mémoire rempli de 0.
    //Enfin, avec MAP_SHARED, on permet aux autres processus mappant la même région d'avoir le même mappage. 
    //Dans ce cas précis ça permet au producteur et au consommateur d'avoir accès à un espace mémoire en commun et modifiable.
    
    if (mp == MAP_FAILED) { //On teste si l'appel à mmap a échoué. Par exemple mémoire insuffisante, fichier invalide,...
        perror("Erreur lors de l'appel mmap"); 
        exit(1); //On termine immédiatement le programme avec un code erreur
    }
    
    //On initialise ensuite les indices à 0 pour commencer à se déplacer depuis le début du tableau
    mp->in = 0;
    mp->out = 0;

    //On initialise ensuite les sémaphores avec la fonction sem_init
    sem_init(&mp->s1, 1, N); //On initialise s1 à N car les 10 emplacement de la file sont vides 
    sem_init(&mp->s2, 1, 0); //On initialise après s2 à 0 car la file est vide au départ (0 place pleine)

    struct sigaction sig; //On initialise ensuite notre signal
    sig.sa_handler = routine_pere; //Par défaut on met la routine du père, on aurait pu mettre celle du fils car le programme s'interrompt dans tous les cas
    sigaction(SIGINT, &sig, NULL); //On active l'écoute du Ctrl+C avec sigaction en attendant que l'utilisateur appuie

    if (fork() == 0){ //Process fils (le producteur)
        
        struct sigaction sig_fils;
        sig_fils.sa_handler = routine_fils;
        sigaction(SIGINT, &sig_fils, NULL);
        int i = 0; //On initialise le compteur de message produit par le fils

        while(1){ //On boucle à l'infini avec while(1) jusqu'à que l'utilisateur presse Ctrl+C

            sem_wait(&mp->s1); //Si s1=0, le fils dort jusqu'à qu'une place se libere dans la file
            
            //On utilise strcpy pour copier une chaine de caractere à l'emplacement mp->in
            strcpy(mp->messages[mp->in], "Je suis le projet de Prog !");
            
            printf("Fils: J'ai écrit le message %d à l'emplacement %d\n", i, mp->in);
            i++; //On incrémente de 1 le compteur à chaque tour de boucle pour avoir le nombre de messages produit par le fils qui augmente

            mp->in = (mp->in + 1) % N; //On incrémente l'indice du tableau d'un 1 sans jamais sortir du tableau
                                       // de taille N, lorsqu'on dépasse le dernier élément, on revient à la premiere position
            
            sem_post(&mp->s2); //On incrémente le compteur de messages, et on réveille le père s'il dormait
            
            sleep(1); //On fait dormir le fils 1 sec par précaution
        }
    }

    else { //Process pere (le consommateur)
        
        while(1){ 
            
            sem_wait(&mp->s2); //On décremente cette fois s2. Si s2 vaut 0 alors la file est vide donc le pere se bloque car il n'a plus rien à consommer

            //On va chercher dans la mmap le string que le consommateur (le pere) va lire à l'indice "out"
            //Ici on utilise une chaine de charactere temporaire pour copier la chaine dessus
            char y[128];
            strcpy(y, mp->messages[mp->out]); 

            printf("Pere: J'ai lu le message '%s' dans l'emplacement %d\n", y, mp->out);

            mp->out = (mp->out + 1) % N; //De meme que précedemment on se déplace dans la file et on revient au départ après etre arrivé au bout avec %N

            sem_post(&mp->s1); //On incrémente s1 qui correspond au nombre d'emplacements vides
                               //Et on réveille le fils s'il dormait
        }

        wait(NULL); //Le pere attend que le fils ait finit, on évite la création de processus zombies

        //Ici on a alloué une mémoire partagée avec une mmap, on oublie juste pas de détruire le sémaphore 
        //Puis de désaouller cette dite mémoire partagée avec munmap pour libérer la mémoire courante, l'équivalent d'un "free()" on peut dire
        sem_destroy(&mp->s1);
        sem_destroy(&mp->s2);
        munmap(mp, sizeof(info_partagee));
    }

    return 0;
}