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
    char messages[N][128]; 
    int in; 
    int out; 
    int arret; //Le même flag partagé
} info_partagee;

// VARIABLES GLOBALES
info_partagee *mp;
sem_t *s1;
sem_t *s2;

// Routine exécutée quand on reçoit SIGINT (Ctrl+C)
void routine_consommateur(int code) {
    printf("\nConsommateur: SIGINT reçu, je préviens le producteur et je quitte !\n");
    
    // On écrit directement dans la mémoire partagée (accessible par l'autre processus)
    // pour signaler qu'un arrêt a été demandé via signal.
    if (mp != NULL) mp->arret = 1;

    // On débloque le producteur s'il est bloqué
    // sem_post est "async-signal-safe", on peut l'appeler dans un handler.
    // Cela incrémente les sémaphores pour réveiller immédiatement l'autre processus s'il dormait sur un sem_wait.
    if (s1 != NULL) sem_post(s1);
    if (s2 != NULL) sem_post(s2);

    // On termine le processus ici. Les descripteurs seront fermés par le noyau.
    exit(0);
}

int main(){
    // Configuration du signal
    // On configure la structure sigaction pour définir comment le processus réagit au signal SIGINT.
    struct sigaction sig;
    sig.sa_handler = routine_consommateur;
    // On effectue l'appel système sigaction qui modifie la table des handlers du noyau pour ce processus.
    sigaction(SIGINT, &sig, NULL);

    printf("[Consommateur] Tentative de connexion dans 1 seconde...\n");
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
    // On mappe la zone mémoire dans l'espace d'adressage du consommateur.
    // La variable globale 'mp' pointera désormais vers la même adresse physique que le producteur.
    mp = mmap(NULL, sizeof(info_partagee), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);

    if (mp == MAP_FAILED) { 
        perror("Erreur lors de l'appel mmap"); 
        exit(1); 
    }
    close(fd);

    // [difference avec le fork] On ouvre les sémaphores existants
    // On récupère les références vers les sémaphores nommés via le système de fichiers virtuel.
    s1 = sem_open(SEM_S1_NAME, 0);
    s2 = sem_open(SEM_S2_NAME, 0);

    if (s1 == SEM_FAILED || s2 == SEM_FAILED) { perror("Erreur sem_open"); exit(1); }

    // SETUP COMMUNICANT / CONSOMMATEUR 
    // Le consommateur s'assure que son tube d'écoute existe (Slide 74)
    // On crée le fichier spécial FIFO s'il n'existe pas.
    mkfifo("/tmp/pipe_cons", 0666);
    
    // Le descripteur est ouvert avec O_NONBLOCK (TP 2.2)
    // Ainsi, le consommateur ne bloque pas s'il n'y a pas de message du communicant
    // On demande un descripteur non-bloquant au noyau.
    int fd_comm = open("/tmp/pipe_cons", O_RDONLY | O_NONBLOCK);
    char buffer_comm[128];


    //Process consommateur
    while(1){ 
        // ECOUTE DU COMMUNICANT / Consommateur
        // Le consommateur vérifie s'il a reçu un ordre
        // On effectue une lecture non bloquante. Retourne -1 si vide, >0 si données.
        int lu = read(fd_comm, buffer_comm, 128);
        
        if (lu > 0) {
            buffer_comm[lu] = '\0'; // Sécurité chaîne C
            
            if (strcmp(buffer_comm, "stop") == 0) {
                printf("\n[Consommateur] Ordre STOP reçu. Arrêt des opérations.\n");
                
                // On modifie le flag partagé pour prévenir l'autre processus.
                mp->arret = 1;
                // On réveille le producteur potentiellement endormi pour qu'il voie le flag d'arrêt.
                sem_post(s1);
                sem_post(s2);
                break;

            } else {
                // Si ce n'est pas stop, c'est un message à afficher (Consigne : "c [string]")
                printf("[Consommateur] MESSAGE DU COMMUNICANT : %s\n", buffer_comm);
            }
        }
        
        // Vérification de l'arrêt
        // On lit la variable partagée. Si le producteur a mis ce flag à 1 (via CTRL+C), on sort de la boucle.
        if (mp->arret == 1) {
            printf("Consommateur: L'autre processus a quitté via Ctrl+C. Je m'arrête.\n");
            break;
        }

        // On attend qu'un item soit disponible (s2 > 0).
        // Si s2 == 0, le thread est suspendu par le noyau.
        // Si un signal (CTRL+C) arrive pendant ce wait, le handler 'routine_consommateur' sera exécuté.
        sem_wait(s2); //On décremente cette fois s2. Si s2 vaut 0 alors la file est vide donc le consommateur se bloque car il n'a plus rien à consommer

        // Vérification après le réveil (si on a été réveillé par la routine de l'autre)
        // Si on a été réveillé par un sem_post provenant du handler de signal de l'autre processus, on doit vérifier le flag.
        if (mp->arret == 1) {
            printf("Consommateur: Le producteur a arrêté (Ctrl+C détecté après réveil). Je quitte.\n");
            break;
        }

        char* y = mp->messages[mp->out]; //On va chercher dans la mmap la valeur que le consommateur va lire à l'indice "out"
        printf("[Consommateur_sigint]: J'ai lu le message %s dans l'emplacement %d\n", y, mp->out);

        mp->out=(mp->out +1)%N; //De meme que précedemment on se déplace dans la file et on revient au départ après etre arrivé au bout avec %N

        // On libère une place (s1++).
        // Si le producteur attendait une place libre, il est réveillé.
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
