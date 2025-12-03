# --- VARIABLES DE COMPILATION ---
CC = gcc
CFLAGS = -Wall -Wextra -g -I. -pthread
LDFLAGS = -lrt -pthread

# --- NOMS DES EXÉCUTABLES ---
EXEC_V1 = main_fork
EXEC_V2_PROD = producteur
EXEC_V2_CONS = consommateur
EXEC_V3 = main_thread
EXEC_COMM = communicant_prog

all: $(EXEC_V1) $(EXEC_V2_PROD) $(EXEC_V2_CONS) $(EXEC_V3) $(EXEC_COMM)

# --- VERSION 1 : FORK ---
# Dépend de common.h : si common.h change, le .c est recompilé
$(EXEC_V1): version_1_fork/main_fork.c common.h
	$(CC) $(CFLAGS) -o $@ version_1_fork/main_fork.c $(LDFLAGS)

# --- VERSION 2 : SÉPARÉS ---
$(EXEC_V2_PROD): version_2_separe/producteur.c common.h
	$(CC) $(CFLAGS) -o $@ version_2_separe/producteur.c $(LDFLAGS)

$(EXEC_V2_CONS): version_2_separe/consommateur.c common.h
	$(CC) $(CFLAGS) -o $@ version_2_separe/consommateur.c $(LDFLAGS)

# --- VERSION 3 : THREADS ---
$(EXEC_V3): version_3_threads/main_thread.c common.h
	$(CC) $(CFLAGS) -o $@ version_3_threads/main_thread.c $(LDFLAGS)

# --- COMMUNICANT ---
$(EXEC_COMM): communicant/communicant.c common.h
	$(CC) $(CFLAGS) -o $@ communicant/communicant.c $(LDFLAGS)

# --- NETTOYAGE ---
clean:
	rm -f $(EXEC_V1) $(EXEC_V2_PROD) $(EXEC_V2_CONS) $(EXEC_V3) $(EXEC_COMM) *.o

.PHONY: all clean