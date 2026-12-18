# EnseaSH

Un micro shell écrit en C pour le TP de synthèse « Ensea in the Shell ».
Il lit une commande, la lance, puis affiche dans le prompt comment elle s'est terminée et combien de temps elle a pris.

Le projet est découpé en un fichier par question (`first_question.c` … `sixth_question.c`), chacun repartant du précédent. Pour compiler la version la plus avancée :

```
gcc -Wall -Wextra sixth_question.c -o enseash
./enseash
```

---

## Question 1 : message d'accueil et prompt

On n'utilise que `write` sur `STDOUT_FILENO`, comme demandé : `printf` met sa sortie en mémoire tampon et s'accorde mal avec `read` et `write`. Pour la longueur des messages, on passe par `strlen` plutôt que de compter les caractères à la main : si on change le texte, on ne risque pas de l'oublier ou de le tronquer.

## Question 2 : la boucle lire - exécuter - afficher

Tout le shell vit dans une fonction `terminal()`, appelée par un `main` minimal. C'est une boucle infinie qui fait trois choses.

- **Lire** avec `read` sur l'entrée standard, dans un buffer dont la taille est une constante nommée (`INPUT_BUFFER_SIZE`). On lit `taille - 1` octets pour toujours avoir la place d'un `'\0'` final.
- **Nettoyer** la ligne : `read` ne termine pas la chaîne et garde le `'\n'` de la touche Entrée, donc on le retire et on ajoute nous-mêmes le `'\0'`. Une ligne vide ramène directement au prompt, sans lancer de processus.
- **Exécuter** avec `fork` puis `execlp` dans le fils, et `wait` dans le père. Il faut passer par un fils parce que `exec` remplace le programme en cours : appelé directement, il ferait disparaître le shell. Si `execlp` échoue (commande inconnue), on affiche la raison avec `perror` et le fils se termine par `exit`, sinon on se retrouverait avec deux shells qui lisent le clavier.

## Question 3 : quitter le shell

Deux façons de sortir de la boucle, avec un message d'au revoir :

- `read` renvoie `0` quand il n'y a plus rien à lire, ce qui correspond à **Ctrl+D**. On affiche alors un retour à la ligne avant « Bye bye... », sinon le message se colle au prompt.
- La commande **`exit`** est repérée par un `strncmp` sur la ligne saisie, *avant* de créer un processus : `exit` est une commande du shell lui-même, il n'y a aucun programme à lancer. La comparaison porte sur toute la ligne, donc `exitt` ne quitte pas le shell. On utilise `strncmp` plutôt que `strcmp` pour borner la lecture, comme le demande le sujet.

## Question 4 : code de retour dans le prompt

Le prompt n'est plus une chaîne fixe : après chaque commande, `build_prompt` le reconstruit à partir du `status` rempli par `wait`.

- `WIFEXITED` / `WEXITSTATUS` si le programme s'est terminé normalement, on affiche `[exit:N]`.
- `WIFSIGNALED` / `WTERMSIG` s'il a été tué par un signal, on affiche `[sign:N]`.

On utilise les macros de `sys/wait.h` plutôt que de décoder les bits du statut à la main, car son format est interne au système. L'écriture se fait avec `snprintf` dans un buffer de taille fixe (`PROMPT_BUFFER_SIZE`), qui ne peut pas déborder. Au démarrage, le prompt vaut simplement `enseash % ` puisqu'aucune commande n'a encore tourné.

## Question 5 : temps d'exécution

On mesure avec `clock_gettime` et l'horloge `CLOCK_MONOTONIC`. Elle ne fait qu'avancer, contrairement à l'heure « murale » qui peut être corrigée (changement d'heure, synchronisation réseau) et fausser une durée.

Le chronomètre démarre juste **avant le `fork`** et s'arrête juste **après le `wait`**, pour compter toute la vie de la commande. Les deux instants sont des `struct timespec` (secondes + nanosecondes) : on soustrait les secondes d'un côté, les nanosecondes de l'autre, et on convertit en millisecondes. La durée est ensuite passée à `build_prompt`, qui l'ajoute au prompt dans les deux cas, terminaison normale ou signal : `[exit:0 | 10ms]`, `[sign:9 | 5ms]`.

## Question 6 : commandes avec arguments

Jusqu'ici, la ligne entière était prise pour un nom de programme, donc `hostname -i` échouait. Il faut deux changements.

- **Découper la ligne** avec `strtok`, dans une fonction `parse_arguments`. Elle remplit un tableau de pointeurs qui désignent directement des morceaux du buffer d'entrée (pas de copie, pas d'allocation) et le termine par `NULL`, comme `exec` l'exige. La taille est bornée par `MAX_ARGS`, avec une case toujours réservée au `NULL`. On découpe *avant* le `fork` : si la ligne ne contient que des espaces, il n'y a aucune commande, on revient au prompt sans créer de processus.
- **Remplacer `execlp` par `execvp`**. La différence est la façon de passer les arguments : `execlp` les attend écrits un par un dans l'appel, donc en nombre fixé à la compilation, alors que `execvp` prend un tableau, dont la taille n'est connue qu'à l'exécution. C'est le seul des deux qui convient à un shell. Le `p` des deux signifie que le programme est cherché dans le `PATH`.

Limite assumée : les guillemets ne sont pas interprétés (`echo "a b"` donne deux arguments).
