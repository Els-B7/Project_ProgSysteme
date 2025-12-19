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

//Structure qui va définir l'info partagée (copiée du producteur)
typedef struct {
    int messages[N]; 
    int in; 
    int out; 
} info_partagee;

int main(){

    printf("[Consommateur] Tentative de connexion dans 1 seconde...\n");
    // On suspend l'exécution du processus pendant 1 seconde (état SLEEPING).
    // Cela permet de laisser le temps au producteur de créer les ressources (shm/sem).
    sleep(1);

    // [difference avec fork] shm_open au lieu de mmap(ANONYMOUS)
    // Dans le fork, le fils héritait de la mémoire du père.
    // Ici, les terminaux ne se connaissent pas. Ils doivent utiliser un NOM ("/memoire...")
    // pour se retrouver dans la RAM du système (/dev/shm).
    int fd = shm_open(SHM_NAME, O_RDWR, 0644);
    if (fd == -1) { 
        perror("Erreur shm_open (Lance le producteur d'abord !)"); 
        exit(1); 
    }

    //On utilise une mmap pour avoir une zone mémoire partagée
    // On demande au système de projeter (mapper) le fichier 'fd' dans l'espace d'adressage virtuel du processus.
    // On obtient un pointeur 'mp' qui permet de lire/écrire directement dans la RAM partagée comme si c'était une variable locale.
    info_partagee *mp = mmap(NULL, sizeof(info_partagee), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);

    if (mp == MAP_FAILED) { 
        perror("Erreur lors de l'appel mmap"); 
        exit(1); 
    }
    // On ferme le descripteur de fichier car le mapping mémoire est actif et suffit pour accéder aux données.
    close(fd);

    // [difference avec le fork] On ouvre les sémaphores existants
    // On récupère les références vers les sémaphores nommés via le système de fichiers virtuel.
    // Le noyau connecte ce processus aux compteurs de synchronisation déjà initialisés par le producteur.
    sem_t *s1 = sem_open(SEM_S1_NAME, 0);
    sem_t *s2 = sem_open(SEM_S2_NAME, 0);

    if (s1 == SEM_FAILED || s2 == SEM_FAILED) { perror("Erreur sem_open"); exit(1); }

    // SETUP COMMUNICANT / CONSOMMATEUR 
    // Le consommateur s'assure que son tube d'écoute existe (Slide 74)
    // On s'assure que le fichier spécial FIFO existe dans /tmp.
    mkfifo("/tmp/pipe_cons", 0666);
    
    // Le descripteur est ouvert avec O_NONBLOCK (TP 2.2)
    // Ainsi, le consommateur ne bloque pas s'il n'y a pas de message du communicant
    // On ouvre le tube en lecture seule.
    // Le flag O_NONBLOCK est crucial : il demande au noyau de ne pas bloquer l'appel open() 
    // ni les futurs appels read() si le tube est vide.
    int fd_comm = open("/tmp/pipe_cons", O_RDONLY | O_NONBLOCK);
    char buffer_comm[128];

    //Process consommateur
    while(1){ //On refait la meme boucle que dans le producteur pour que le consommateur consomme exactement ce qui a été produit

        // ECOUTE DU COMMUNICANT / Consommateur
        // Le consommateur vérifie s'il a reçu un ordre
        // On interroge le tube. Grâce à O_NONBLOCK, si le tube est vide, read retourne immédiatement -1 ou 0
        // au lieu de mettre le processus en attente.
        int lu = read(fd_comm, buffer_comm, 128);
        
        if (lu > 0) {
            buffer_comm[lu] = '\0'; // Sécurité chaîne C
            
            if (strcmp(buffer_comm, "stop") == 0) {
                printf("\n[Consommateur] Ordre STOP reçu. Arrêt des opérations.\n");
                break;
            } else {
                // Si ce n'est pas stop, c'est un message à afficher (Consigne : "c [string]")
                printf("[Consommateur] MESSAGE DU COMMUNICANT : %s\n", buffer_comm);
            }
        }

        // On décrémente s2 (items disponibles).
        // Si s2 == 0, le noyau change l'état du processus de RUNNING à WAITING/BLOCKED.
        // Il ne consommera plus de cycle CPU tant que le producteur ne fera pas un sem_post.
        sem_wait(s2); //On décremente cette fois s2. Si s2 vaut 0 alors la file est vide donc le consommateur se bloque car il n'a plus rien à consommer

        // On lit l'entier directement dans la mémoire partagée via le pointeur mp.
        // C'est un accès mémoire direct (très rapide), pas un appel système.
        int y = mp->messages[mp->out]; //On va chercher dans la mmap la valeur que le consommateur va lire à l'indice "out"

        printf("[Consommateur: cons_int] J'ai lu le nombre %d dans l'emplacement %d\n", y, mp->out);

        mp->out=(mp->out +1)%N; //De meme que précedemment on se déplace dans la file et on revient au départ après etre arrivé au bout avec %N

        // On incrémente s1 pour signaler une place libre.
        // Si le producteur est bloqué en attente d'écriture, le noyau le réveille (READY) pour qu'il reprenne l'exécution.
        sem_post(s1); //On incrémente s1 qui correspond au nombre d'emplacements vides
                      //Et on réveille le producteur s'il dormait
    }

    //Ici on a alloué une mémoire partagée avec shm_open/mmap

    // sem_close(...) et munmap(...) sont faits automatiquement par le return 0 donc aucune utilité
    
    // S'il était exécuté, voici ce qu'il ferait :
    // sem_close libère les ressources associées au sémaphore dans ce processus.
    // sem_close(s1);
    // sem_close(s2);
    // munmap détache la zone de mémoire partagée de l'espace d'adressage du processus.
    // munmap(mp, sizeof(info_partagee));

    // sem_unlink demande au noyau de supprimer le nom du sémaphore du système de fichiers.
    // C'est indispensable pour nettoyer le système, sinon les fichiers restent dans /dev/shm ou /dev/sem.
    sem_unlink(SEM_S1_NAME);
    sem_unlink(SEM_S2_NAME);

    // shm_unlink supprime l'objet mémoire partagée du système (libère la RAM persistante).
    shm_unlink(SHM_NAME); //On détruit l'objet mémoire partagée du système

    printf("[Consommateur] Terminé");
    return 0;
}
