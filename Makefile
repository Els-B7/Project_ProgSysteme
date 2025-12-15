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
EXEC_THREAD_INT = thread_int
EXEC_COMM = communicant_exec

all: $(EXEC_FORK_INT) $(EXEC_FORK_STRING) $(EXEC_FORK_SIGINT) \
     $(EXEC_PRODUCTEUR_INT) $(EXEC_CONSOMMATEUR_INT) $(EXEC_THREAD_INT) $(EXEC_COMM)

# --- VERSION 1 : FORK ---
$(EXEC_FORK_INT): version_1_fork/fork_int.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

$(EXEC_FORK_STRING): version_1_fork/fork_string.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

$(EXEC_FORK_SIGINT): version_1_fork/fork_sigint.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

# --- VERSION 2 : SÉPARÉS ---
$(EXEC_PRODUCTEUR_INT): version_2_separe/producteur_int.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

$(EXEC_CONSOMMATEUR_INT): version_2_separe/consommateur_int.c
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
	      $(EXEC_PRODUCTEUR_INT) $(EXEC_CONSOMMATEUR_INT) $(EXEC_THREAD_INT) $(EXEC_COMM)
