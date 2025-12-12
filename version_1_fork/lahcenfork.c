//Toutes les libraires dont l'on aura besoin:
#include <stdlib.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <semaphore.h>
#include <sys/mman.h> //pour PROT_READ, PROT_WRITE,...
#define N 10 //le nombre de message de la file, qu'on va utiliser dans le tableau, 10 c'est arbitraire on aurait pu mettre 5


//Structure qui va définir l'info partagée par le producteur au consommateur
typedef struct {
    char messages[N][128]; //on se restreint à un tableau de 128 caracteres par mot et N=10 pour le nombre de "compartiments" 
                           //C'est à dire qu'on a l'espace pour 10 mots de 128 caracteres max pour la file.
    int in; //indice ou le producteur va écrire
    int out; //indicé ou le consommateur va lire
    //Nos 2 sémaphores s1 et s2:
    sem_t s1; //Semaphore pour les emplacements vides
    sem_t s2; //Semaphore pour les emplacements pleins
}info_partagee;

//Maintenant on va se baser sur l'explication proposée dans le cours
//On initialise le nombre de message qu'on peut mettre en mémoire
//et qui servira de blocage pour le producteur lorsqu'il passera à 0,
//et l'autre qu'on initialise à 0 et qui servira de blocage pour le consommateur.

int main(){

    //On utilise une mmap pour avoir une zone mémoire partagée anonyme entre le processus fils et le pere
    info_partagee *mp = mmap(NULL, sizeof(info_partagee),PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0); //"mp" pour "memoire partagée", plus facile à retenir

    if (mp == MAP_FAILED) { //On teste si l'appel à mmap a échoué. Par exemple mémoire insuffisante, fichier invalide,...
        perror("Erreur lors de l'appel mmap"); 
        exit(1); //On termine le programme avec un code erreur
    }

    //On initialise ensuite les indices à 0 pour commencer à se déplacer depuis le début du tableau
    mp->in=0;
    mp->out=0;

    //On initialise ensuite les sémaphores avec la fonction sem_init
    sem_init(&mp->s1, 1, N); //On initialise s1 à N car les 10 emplacement de la file sont vides 
    sem_init(&mp->s2, 1, 0); //On initialise après s2 à 0 car la file est vide au départ (0 place pleine)

    if (fork()==0){ //Process fils (le producteur)
        for(int i=0;i<20;i++){ //On créer 20 messages à travers cette boucle for (le fils produit 20 messages)

            sem_wait(&mp->s1); //Si s1=0, le fils dort jusqu'à qu'une place se libere dans la file
             %d\
            //On utilise strcpy pour copier une chaine simple.
            // C'est plus simple à lire : "Prends ce texte et mets-le dans mp->messages[mp->in]"
            strcpy(mp->messages[mp->in], "Je suis le projet de Prog !");
            
            // Si tu veux vraiment voir que ça avance, on l'affiche juste dans le terminal ici
            printf("Fils: J'ai écrit le message %d à l'emplacement %d\n", i, mp->in);

            mp->in = (mp->in + 1) % N;
            sem_post(&mp->s2);
            sleep(1);
        }
        exit(0);
    }
    else{
        for(int i=0;i<20;i++){
            
        }
    }







}
