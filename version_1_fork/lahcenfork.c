//Toutes les libraires dont l'on aura besoin:
#include <stdlib.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <semaphore.h>
#define _GNU_SOURCE //
#include <sys/mman.h> //pour PROT_READ,...



typedef struct {
    char messages[128]; //on se restreint à un tableau de 128 caracteres
    int in; //indice ou le producteur va écrire
    int out; //indicé ou le consommateur va lire
    //Nos 2 sémaphores s1 et s2:
    sem_t s1;
    sem_t s2;
}info_partagee;

//Maintenant on va se baser sur l'explication proposée dans le cours
//On initialise le nombre de message qu'on peut mettre en mémoire
//et qui servira de blocage pour le producteur lorsqu'il passera à 0,
//et l'autre qu'on initialise à 0 et qui servira de blocage pour le consommateur.

int main(){

    //On utilise mmap pour avoir une zone mémoire partagée entre le process fils et le pere
    info_partagee *mp = mmap(NULL, sizeof(info_partagee),PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0); //"mp" pour "memoire partagée", plus facile à retenir

    //On initialise ensuite les indices à 0 pour commencer à se déplacer depuis le début du tableau
    mp->in=0;
    mp->out=0;


                            






}
