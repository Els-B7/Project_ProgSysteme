#ifndef COMMON_H
#define COMMON_H

// Bibliothèques nécessaires à la communication et la synchronisation

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <semaphore.h>

// Constantes

#define N 10 // Taille max du tampon circulaire 
#define SHM_NAME "/mon_shm" // Nom de la zone de memoire partagé

// Noms des sémaphores

#define SEM_VIDE "/sem_vide"    
#define SEM_PLEIN "/sem_plein"  
#define SEM_MUTEX "/sem_mutex"

// Structure de Données partagée

typedef struct {
    int buffer[N];  
    int in;         
    int out;        
} shared_data_t;

#endif