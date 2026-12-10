DEBUT

    Afficher le message d'accueil

    TANT QUE vrai FAIRE

        Afficher le prompt "enseash % "

        Lire la commande avec read()

        SI erreur de lecture OU fin de fichier ALORS
            Sortir de la boucle
        FIN SI

        Ajouter '\0' à la fin de la chaîne
        Supprimer le caractère '\n'

        SI la commande est vide ALORS
            Revenir au début de la boucle
        FIN SI

        pid ← fork()

        SI pid == 0 ALORS

            // Processus fils
            Exécuter la commande avec execlp()

            // Si execlp échoue
            Afficher un message d'erreur
            Terminer le processus fils avec _exit()

        SINON SI pid > 0 ALORS

            // Processus père
            Attendre la fin du fils avec waitpid()

        SINON

            Afficher une erreur de création du processus

        FIN SI

    FIN TANT QUE

FIN