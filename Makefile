# --- VARIABLES DE COMPILATION ---
CC = gcc
# -pthread est nécessaire pour la compilation et l'édition de liens avec les threads POSIX
CFLAGS = -Wall -Wextra -g -I. -pthread -D_GNU_SOURCE
LDFLAGS = -lrt -pthread

# --- NOMS DES EXÉCUTABLES ---

# Version 1 : Fork
EXEC_FORK_INT = fork_int
EXEC_FORK_STRING = fork_string
EXEC_FORK_SIGINT = fork_sigint

# Version 2 : Séparés
EXEC_PRODUCTEUR_INT = producteur_int
EXEC_CONSOMMATEUR_INT = consommateur_int

EXEC_PRODUCTEUR_STRING = producteur_string
EXEC_CONSOMMATEUR_STRING = consommateur_string

EXEC_PRODUCTEUR_SIGINT = producteur_sigint
EXEC_CONSOMMATEUR_SIGINT = consommateur_sigint

# Version 3 : Threads 
EXEC_THREAD_INT = thread_int
EXEC_THREAD_STRING = thread_string
EXEC_THREAD_SIGINT = thread_sigint

# Communicant
EXEC_COMM = communicant_exec

# --- CIBLE PRINCIPALE (TOUT COMPILER) ---
all: $(EXEC_FORK_INT) $(EXEC_FORK_STRING) $(EXEC_FORK_SIGINT) \
     $(EXEC_PRODUCTEUR_INT) $(EXEC_CONSOMMATEUR_INT) \
     $(EXEC_PRODUCTEUR_STRING) $(EXEC_CONSOMMATEUR_STRING) \
     $(EXEC_PRODUCTEUR_SIGINT) $(EXEC_CONSOMMATEUR_SIGINT) \
     $(EXEC_THREAD_INT) $(EXEC_THREAD_STRING) $(EXEC_THREAD_SIGINT) \
     $(EXEC_COMM)

# --- VERSION 1 : FORK ---
$(EXEC_FORK_INT): version_1_fork/fork_int.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

$(EXEC_FORK_STRING): version_1_fork/fork_string.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

$(EXEC_FORK_SIGINT): version_1_fork/fork_sigint.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

# --- VERSION 2 : SÉPARÉS ---
# Version Entiers
$(EXEC_PRODUCTEUR_INT): version_2_separe/producteur_int.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

$(EXEC_CONSOMMATEUR_INT): version_2_separe/consommateur_int.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

# Version Strings
$(EXEC_PRODUCTEUR_STRING): version_2_separe/producteur_string.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

$(EXEC_CONSOMMATEUR_STRING): version_2_separe/consommateur_string.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

# Version SIGINT (Ctrl+C)
$(EXEC_PRODUCTEUR_SIGINT): version_2_separe/producteur_sigint.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

$(EXEC_CONSOMMATEUR_SIGINT): version_2_separe/consommateur_sigint.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

# --- VERSION 3 : THREADS ---
$(EXEC_THREAD_INT): version_3_threads/thread_int.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

$(EXEC_THREAD_STRING): version_3_threads/thread_string.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

$(EXEC_THREAD_SIGINT): version_3_threads/thread_sigint.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

# --- COMMUNICANT ---
$(EXEC_COMM): communicant/communicant.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

# --- NETTOYAGE ---
clean:
	rm -f *.o \
          $(EXEC_FORK_INT) $(EXEC_FORK_STRING) $(EXEC_FORK_SIGINT) \
          $(EXEC_PRODUCTEUR_INT) $(EXEC_CONSOMMATEUR_INT) \
          $(EXEC_PRODUCTEUR_STRING) $(EXEC_CONSOMMATEUR_STRING) \
          $(EXEC_PRODUCTEUR_SIGINT) $(EXEC_CONSOMMATEUR_SIGINT) \
          $(EXEC_THREAD_INT) $(EXEC_THREAD_STRING) $(EXEC_THREAD_SIGINT) \
          $(EXEC_COMM)