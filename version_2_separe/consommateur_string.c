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
    char messages[N][128]; 
    int in; 
    int out; 
} info_partagee;

int main(){

    printf("[Consommateur] Tentative de connexion dans 1 seconde...\n");
    // On met le processus en sommeil pour 1 seconde pour laisser le temps au producteur de s'initialiser.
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
    // On demande au système d'attacher (mapper) cette zone mémoire partagée à l'espace d'adressage du processus consommateur.
    // Cela crée un pointeur 'mp' qui pointe vers la même mémoire physique que le pointeur 'mp' du producteur.
    info_partagee *mp = mmap(NULL, sizeof(info_partagee), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);

    if (mp == MAP_FAILED) { 
        perror("Erreur lors de l'appel mmap"); 
        exit(1); 
    }
    // On libère le descripteur de fichier car le mapping mémoire est maintenant actif.
    close(fd);

    //[difference avec le fork] On ouvre les sémaphores existants
    // On se connecte aux sémaphores nommés créés par le producteur via le système de fichiers virtuel.
    // Le 2ème argument '0' indique qu'on ne cherche pas à créer, mais juste à ouvrir.
    sem_t *s1 = sem_open(SEM_S1_NAME, 0);
    sem_t *s2 = sem_open(SEM_S2_NAME, 0);

    if (s1 == SEM_FAILED || s2 == SEM_FAILED) { perror("Erreur sem_open"); exit(1); }

    // SETUP COMMUNICANT / CONSOMMATEUR 
    // Le consommateur s'assure que son tube d'écoute existe (Slide 74)
    // On crée le point d'entrée FIFO dans /tmp s'il n'existe pas déjà.
    mkfifo("/tmp/pipe_cons", 0666);
    
    // Le descripteur est ouvert avec O_NONBLOCK (TP 2.2)
    // Ainsi, le consommateur ne bloque pas s'il n'y a pas de message du communicant
    // On demande un descripteur non-bloquant. Si personne n'écrit dans le tube, l'ouverture réussit quand même.
    int fd_comm = open("/tmp/pipe_cons", O_RDONLY | O_NONBLOCK);
    char buffer_comm[128];

    //Process consommateur
    while(1){ 

        // ECOUTE DU COMMUNICANT / Consommateur
        // Le consommateur vérifie s'il a reçu un ordre
        // On effectue un appel système de lecture non bloquante.
        // Le noyau vérifie si des données sont dans le tampon du tube. Si non, il retourne -1 immédiatement.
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
        
        // On effectue une opération atomique sur s2 (items disponibles).
        // Si s2 > 0, on décrémente et on continue.
        // Si s2 == 0, le noyau bloque ce processus (état WAITING), libérant le CPU pour d'autres tâches.
        sem_wait(s2); //On décremente cette fois s2. Si s2 vaut 0 alors la file est vide donc le consommateur se bloque

        //On va chercher dans la mmap le string que le consommateur va lire à l'indice "out"
        char y[128];
        // On lit directement depuis la zone de mémoire partagée (mp->messages) vers la mémoire locale (y).
        // Cette lecture est sûre car nous sommes protégés par le sémaphore s2 acquis juste avant.
        strcpy(y, mp->messages[mp->out]);
        printf("[Consommateur_sigint]: J'ai lu le message '%s' dans l'emplacement %d\n", y, mp->out);


        mp->out=(mp->out +1)%N; //De meme que précedemment on se déplace dans la file avec le modulo %N

        // On incrémente s1 (places libres).
        // Si le producteur est bloqué en attente de place (sem_wait(s1)), le noyau le réveillera.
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
    sem_unlink(SEM_S1_NAME);
    sem_unlink(SEM_S2_NAME);

    // shm_unlink supprime l'objet mémoire partagée du système (libère la RAM persistante).
    shm_unlink(SHM_NAME); //On détruit l'objet mémoire partagée du système

    printf("[Consommateur] Terminé");
    return 0;
}
