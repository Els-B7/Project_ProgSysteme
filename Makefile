# --- VARIABLES DE COMPILATION ---
CC = gcc
CFLAGS = -Wall -Wextra -g -I. -pthread -D_GNU_SOURCE
LDFLAGS = -lrt -pthread

# --- NOMS DES EXÉCUTABLES ---
EXEC_FORK_INT = fork_int
EXEC_FORK_STRING = fork_string
EXEC_FORK_SIGINT = fork_sigint

EXEC_PRODUCTEUR_INT = producteur_int
EXEC_CONSOMMATEUR_INT = consommateur_int

# Noms pour la version séparée en string
EXEC_PRODUCTEUR_STRING = producteur_string
EXEC_CONSOMMATEUR_STRING = consommateur_string

# AJOUT : Noms pour la version séparée avec SIGINT (Ctrl+C)
EXEC_PRODUCTEUR_SIGINT = producteur_sigint
EXEC_CONSOMMATEUR_SIGINT = consommateur_sigint

EXEC_THREAD_INT = thread_int
EXEC_COMM = communicant_exec

# --- CIBLE PRINCIPALE (TOUT COMPILER) ---
all: $(EXEC_FORK_INT) $(EXEC_FORK_STRING) $(EXEC_FORK_SIGINT) \
     $(EXEC_PRODUCTEUR_INT) $(EXEC_CONSOMMATEUR_INT) \
     $(EXEC_PRODUCTEUR_STRING) $(EXEC_CONSOMMATEUR_STRING) \
     $(EXEC_PRODUCTEUR_SIGINT) $(EXEC_CONSOMMATEUR_SIGINT) \
     $(EXEC_THREAD_INT) $(EXEC_COMM)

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

# AJOUT : Version SIGINT (Ctrl+C)
$(EXEC_PRODUCTEUR_SIGINT): version_2_separe/producteur_sigint.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

$(EXEC_CONSOMMATEUR_SIGINT): version_2_separe/consommateur_sigint.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

# --- VERSION 3 : THREADS ---
$(EXEC_THREAD_INT): version_3_threads/thread_int.c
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
          $(EXEC_THREAD_INT) $(EXEC_COMM)