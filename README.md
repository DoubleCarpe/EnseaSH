# EnseaSH

🇬🇧 *English version [below](#english-version).*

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

---

# English version

# EnseaSH

A tiny shell written in C for the "Ensea in the Shell" project.
It reads a command, runs it, and shows in the prompt how it ended and how long it took.

The project is split into one file per question (`first_question.c` … `sixth_question.c`), each one starting from the previous one. To build the most advanced version:

```
gcc -Wall -Wextra sixth_question.c -o enseash
./enseash
```

---

## Question 1: welcome message and prompt

We only use `write` on `STDOUT_FILENO`, as required: `printf` buffers its output and does not mix well with `read` and `write`. For the length of the messages we rely on `strlen` instead of counting characters by hand, so changing a text can't leave us with a wrong or truncated length.

## Question 2: the read - eval - print loop

The whole shell lives in a `terminal()` function, called by a minimal `main`. It is an infinite loop doing three things.

- **Read** with `read` on standard input, into a buffer whose size is a named constant (`INPUT_BUFFER_SIZE`). We read `size - 1` bytes so there is always room for a final `'\0'`.
- **Clean up** the line: `read` doesn't terminate the string and keeps the `'\n'` from the Enter key, so we remove it and add the `'\0'` ourselves. An empty line goes straight back to the prompt without starting any process.
- **Execute** with `fork` then `execlp` in the child, and `wait` in the parent. A child is needed because `exec` replaces the running program: called directly, it would make the shell disappear. If `execlp` fails (unknown command), we print the reason with `perror` and the child ends with `exit`, otherwise we would end up with two shells reading the keyboard.

## Question 3: leaving the shell

Two ways out of the loop, both with a goodbye message:

- `read` returns `0` when there is nothing left to read, which is what **Ctrl+D** does. We print a newline before "Bye bye...", otherwise the message sticks to the prompt.
- The **`exit`** command is detected with a `strncmp` on the typed line, *before* creating any process: `exit` belongs to the shell itself, there is no program to run. The comparison covers the whole line, so `exitt` does not quit the shell. We use `strncmp` rather than `strcmp` to bound the read, as the subject asks.

## Question 4: exit code in the prompt

The prompt is no longer a fixed string: after each command, `build_prompt` rebuilds it from the `status` filled in by `wait`.

- `WIFEXITED` / `WEXITSTATUS` if the program ended normally, we print `[exit:N]`.
- `WIFSIGNALED` / `WTERMSIG` if it was killed by a signal, we print `[sign:N]`.

We use the macros from `sys/wait.h` instead of decoding the status bits by hand, because the layout of the status is system-specific. The text is written with `snprintf` into a fixed-size buffer (`PROMPT_BUFFER_SIZE`), which can't overflow. At startup the prompt is simply `enseash % ` since no command has run yet.

## Question 5: execution time

We measure with `clock_gettime` and the `CLOCK_MONOTONIC` clock. It only moves forward, unlike the wall-clock time, which can be adjusted (time change, network sync) and skew a duration.

The timer starts right **before the `fork`** and stops right **after the `wait`**, so it covers the whole life of the command. Both instants are `struct timespec` (seconds + nanoseconds): we subtract the seconds on one side, the nanoseconds on the other, and convert to milliseconds. The duration is then passed to `build_prompt`, which adds it to the prompt in both cases, normal exit or signal: `[exit:0 | 10ms]`, `[sign:9 | 5ms]`.

## Question 6: commands with arguments

Until now the whole line was taken as a program name, so `hostname -i` failed. Two changes are needed.

- **Split the line** with `strtok`, in a `parse_arguments` function. It fills an array of pointers that point directly into pieces of the input buffer (no copy, no allocation) and ends it with `NULL`, as `exec` requires. The size is bounded by `MAX_ARGS`, with one slot always kept for the `NULL`. We split *before* the `fork`: if the line only contains spaces there is no command, so we go back to the prompt without creating a process.
- **Replace `execlp` with `execvp`**. The difference is how arguments are passed: `execlp` expects them written one by one in the call, so their number is fixed at compile time, whereas `execvp` takes an array whose size is only known at run time. Only the latter suits a shell. In both, the `p` means the program is looked up in the `PATH`.

Known limitation: quotes are not interpreted (`echo "a b"` gives two arguments).
