// Lancer dans 2 terminales les programmes separrement 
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

#define N 10 //le nombre de message de la file

// Noms pour identifier les ressources (Obligatoire car les processus sont séparés)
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
    int fd = shm_open(SHM_NAME, O_CREAT | O_RDWR, 0644);
    if (fd == -1) { perror("Erreur shm_open"); exit(1); }

    //La taille de la zone mémoire
    if (ftruncate(fd, sizeof(info_partagee)) == -1) { perror("ftruncate"); exit(1); }

    //On utilise une mmap pour avoir une zone mémoire partagée
    info_partagee *mp = mmap(NULL, sizeof(info_partagee), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0); //"mp" pour "memoire partagée"

    //Ici avec MAP_SHARED, on permet aux autres processus mappant la même région d'avoir le même mappage.
    if (mp == MAP_FAILED) { //On teste si l'appel à mmap a échoué.
        perror("Erreur lors de l'appel mmap"); 
        exit(1); //On termine le programme avec un code erreur
    }
    close(fd); //On peut fermer le descripteur

    //On initialise ensuite les indices à 0
    mp->in=0;
    mp->out=0;

    //On initialise ensuite les sémaphores avec la fonction sem_open (version nommée de sem_init)
    sem_t *s1 = sem_open(SEM_S1_NAME, O_CREAT, 0644, N); //On initialise s1 à N car les 10 emplacement de la file sont vides 
    sem_t *s2 = sem_open(SEM_S2_NAME, O_CREAT, 0644, 0); //On initialise après s2 à 0 car la file est vide au départ (0 place pleine)

    if (s1 == SEM_FAILED || s2 == SEM_FAILED) { perror("Erreur sem_open"); exit(1); }

    // SETUP COMMUNICANT
    // -------------------------
    // Le producteur crée le tube nommé (cf. Slide 74)
    mkfifo("/tmp/pipe_prod", 0666); 
    
    // Ouverture en lecture NON BLOQUANTE (cf. TP 2.2)
    // Cela permet de ne pas bloquer le producteur si le communicant ne parle pas.
    int fd_comm = open("/tmp/pipe_prod", O_RDONLY | O_NONBLOCK); 
    char buffer_comm[128];
    // -------------------------

    //Process producteur
    for(int i=0;i<20;i++){ //On créer 20 messages à travers cette boucle for (le producteur produit 20 messages)

        // On prépare un message par défaut dans un buffer temporaire
        char buffer_temp[128];
        sprintf(buffer_temp, "Message_Automatique_%d", i);

        sem_wait(s1); //Si s1=0, le producteur dort jusqu'à qu'une place se libere dans la file
        
        // ECOUTE DU COMMUNICANT 
        // -----------------------------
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
        // -----------------------------

        //On utilise strcpy pour copier une chaine de caractere à l'emplacement mp->in
        strcpy(mp->messages[mp->in], "Je suis le projet de Prog !");

        
        printf("Producteur: J'ai écrit le message %d à l'emplacement %d\n", i, mp->in);

        mp->in = (mp->in + 1) % N; //On incrémente l'indice du tableau d'un 1 sans jamais sortir du tableau
                                   // de taille N, lorsqu'on dépasse le dernier élément, on revient à la premiere position
        
        sem_post(s2); //On incrémente le compteur de message, et on réveille le consommateur s'il dormait
        
        sleep(1); //On fait dormir le producteur 1 sec par précaution
    }
    // // Nettoyage final (optionnel car le programme s'arrête)
    // munmap(mp, sizeof(info_partagee));
    // sem_close(s1);
    // sem_close(s2);
    // // On ne fait pas sem_unlink ici car le consommateur en a peut-être encore besoin
    // // shm_unlink non plus

    return 0;
}