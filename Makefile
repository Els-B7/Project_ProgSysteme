# --- VARIABLES DE COMPILATION ---
CC = gcc
CFLAGS = -Wall -Wextra -g -I. -pthread
LDFLAGS = -lrt -pthread

# --- NOMS DES EXÉCUTABLES ---
EXEC_FORKINT = forkint
EXEC_FORKSTRING = forkstring
EXEC_FORKSIGINT = forksigint

EXEC_PRODUCTEUR = producteur
EXEC_CONSOMMATEUR = consommateur
EXEC_THREAD = thread
EXEC_COMM = communicant

all: $(EXEC_FORKENTIER) $(EXEC_FORKSTRING) $(EXEC_FORKSIGINT) \
     $(EXEC_PRODUCTEUR) $(EXEC_CONSOMMATEUR) $(EXEC_THREAD) $(EXEC_COMM)

# --- VERSION 1 : FORK ---
$(EXEC_FORKENTIER): version_1_fork/forkentier.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

$(EXEC_FORKSTRING): version_1_fork/forkstring.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

$(EXEC_FORKSIGINT): version_1_fork/forksigint.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

# --- VERSION 2 : SÉPARÉS ---
$(EXEC_PRODUCTEUR): version_2_separe/producteur.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

$(EXEC_CONSOMMATEUR): version_2_separe/consommateur.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

# --- VERSION 3 : THREADS ---
$(EXEC_THREAD): version_3_threads/thread.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

# --- COMMUNICANT ---
$(EXEC_COMM): communicant/communicant.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

# --- NETTOYAGE ---
clean:
	rm -f $(EXEC_FORKENTIER) $(EXEC_FORKSTRING) $(EXEC_FORKSIGINT) \
	      $
