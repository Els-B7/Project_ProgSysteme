# Exécution des Versions

1. Version Processus (Fork)

Le père et le fils partagent une mémoire anonyme.

Version Entiers : ./fork_int

Version Strings : ./fork_string

Version Signal : ./fork_sigint (Faites Ctrl+C pour voir qui intercepte le signal).

2. Version Threads (Processus Légers)

Les threads partagent la mémoire globale du processus.

Version Entiers : ./thread_int

Version Strings : ./thread_string

Version Signal : ./thread_sigint

3. Version Processus Séparés (Indépendants)

Nécessite deux terminaux. Ces programmes utilisent la mémoire partagée nommée (shm_open) et des sémaphores nommés.
Pour les Entiers :

Terminal 1 : ./consommateur_int

Terminal 2 : ./producteur_int

Pour les Strings :

Terminal 1 : ./consommateur_string

Terminal 2 : ./producteur_string

Pour les Signaux :

Terminal 1 : ./consommateur_sigint

Terminal 2 : ./producteur_sigint

4. Utilisation du Communicant (Télécommande)

Le programme communicant permet d'envoyer des ordres aux producteurs et consommateurs en cours d'exécution (quelle que soit la version lancée : Fork, Thread ou Séparé).

Lancer d'abord une version du projet (ex: ./fork_string) dans un Terminal 1.

Ouvrez un Terminal 2 et lancez : ./communicant_exec

Commandes disponibles :
Dans le communicant, tapez :

p [message] : Envoie un message au Producteur (qui remplacera son message automatique par celui-ci).

Exemple : p Bonjour ou p 123 (pour la version int).

c [message] : Envoie un message au Consommateur (qui l'affichera).

Exemple : c Maintenance_Prevue

p stop : Arrête proprement le Producteur.

c stop : Arrête proprement le Consommateur.

ctrl + c : Quitte le communicant seulement.
