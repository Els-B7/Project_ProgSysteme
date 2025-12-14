# --- VARIABLES DE COMPILATION ---
CC = gcc
CFLAGS = -Wall -Wextra -g -I. -pthread
LDFLAGS = -lrt -pthread

# --- NOMS DES EXÉCUTABLES ---
EXEC_FORKENTIER = forkentier
EXEC_FORKSTRING = forkstring
EXEC_FORKSIGINT = forksigint

EXEC_V2_PROD = producteur
EXEC_V2_CONS = consommateur
EXEC_V3 = main_thread
EXEC_COMM = communicant_prog

all: $(EXEC_FORKENTIER) $(EXEC_FORKSTRING) $(EXEC_FORKSIGINT) \
     $(EXEC_V2_PROD) $(EXEC_V2_CONS) $(EXEC_V3) $(EXEC_COMM)

# --- VERSION 1 : FORK ---
$(EXEC_FORKENTIER): version_1_fork/forkentier.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

$(EXEC_FORKSTRING): version_1_fork/forkstring.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

$(EXEC_FORKSIGINT): version_1_fork/forksigint.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

# --- VERSION 2 : SÉPARÉS ---
$(EXEC_V2_PROD): version_2_separe/producteur.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

$(EXEC_V2_CONS): version_2_separe/consommateur.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

# --- VERSION 3 : THREADS ---
$(EXEC_V3): version_3_threads/main_thread.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

# --- COMMUNICANT ---
$(EXEC_COMM): communicant/communicant.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

# --- NETTOYAGE ---
clean:
	rm -f $(EXEC_FORKENTIER) $(EXEC_FORKSTRING) $(EXEC_FORKSIGINT) \
	      $
