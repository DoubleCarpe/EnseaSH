# EnseaSH

🇬🇧 *English version [below](#english-version).*

Un micro shell écrit en C pour le TP de synthèse « Ensea in the Shell ».
Il lit une commande, la lance, puis affiche dans le prompt comment elle s'est terminée et combien de temps elle a pris.

Le projet est découpé en un fichier par question (`first_question.c` … `seventh_question.c`), chacun repartant du précédent. Pour compiler la version la plus avancée :

```
gcc -Wall -Wextra seventh_question.c -o enseash
./enseash
```

---

## Question 1 : message d'accueil et prompt

On n'utilise que `write` sur `STDOUT_FILENO`, comme demandé : `printf` met sa sortie en mémoire tampon et s'accorde mal avec `read` et `write`. Pour la longueur des messages, on passe par `strlen` plutôt que de compter les caractères à la main : si on change le texte, on ne risque pas de l'oublier ou de le tronquer.

```c
ssize_t write(int fd, const void *buf, size_t count); // écrit count octets sur fd
size_t  strlen(const char *s);                        // longueur de s, sans le '\0'
```

## Question 2 : la boucle lire - exécuter - afficher

Tout le shell vit dans une fonction `terminal()`, appelée par un `main` minimal. C'est une boucle infinie qui fait trois choses.

- **Lire** avec `read` sur l'entrée standard, dans un buffer dont la taille est une constante nommée (`INPUT_BUFFER_SIZE`). On lit `taille - 1` octets pour toujours avoir la place d'un `'\0'` final.
- **Nettoyer** la ligne : `read` ne termine pas la chaîne et garde le `'\n'` de la touche Entrée, donc on le retire et on ajoute nous-mêmes le `'\0'`. Une ligne vide ramène directement au prompt, sans lancer de processus.
- **Exécuter** avec `fork` puis `execlp` dans le fils, et `wait` dans le père. Il faut passer par un fils parce que `exec` remplace le programme en cours : appelé directement, il ferait disparaître le shell. Si `execlp` échoue (commande inconnue), on affiche la raison avec `perror` et le fils se termine par `exit`, sinon on se retrouverait avec deux shells qui lisent le clavier.

```c
ssize_t read(int fd, void *buf, size_t count);  // octets lus, 0 en fin d'entrée, -1 si erreur
pid_t   fork(void);                             // 0 dans le fils, PID du fils dans le père
int     execlp(const char *file, const char *arg, ... /* (char *)NULL */);
pid_t   wait(int *wstatus);                     // bloque jusqu'à la fin d'un fils
```

## Question 3 : quitter le shell

Deux façons de sortir de la boucle, avec un message d'au revoir :

- `read` renvoie `0` quand il n'y a plus rien à lire, ce qui correspond à **Ctrl+D**. On affiche alors un retour à la ligne avant « Bye bye... », sinon le message se colle au prompt.
- La commande **`exit`** est repérée par un `strncmp` sur la ligne saisie, *avant* de créer un processus : `exit` est une commande du shell lui-même, il n'y a aucun programme à lancer. La comparaison porte sur toute la ligne, donc `exitt` ne quitte pas le shell. On utilise `strncmp` plutôt que `strcmp` pour borner la lecture, comme le demande le sujet.

```c
int strncmp(const char *s1, const char *s2, size_t n); // 0 si les n premiers caractères sont égaux
```

## Question 4 : code de retour dans le prompt

Le prompt n'est plus une chaîne fixe : après chaque commande, `build_prompt` le reconstruit à partir du `status` rempli par `wait`.

- `WIFEXITED` / `WEXITSTATUS` si le programme s'est terminé normalement, on affiche `[exit:N]`.
- `WIFSIGNALED` / `WTERMSIG` s'il a été tué par un signal, on affiche `[sign:N]`.

On utilise les macros de `sys/wait.h` plutôt que de décoder les bits du statut à la main, car son format est interne au système. L'écriture se fait avec `snprintf` dans un buffer de taille fixe (`PROMPT_BUFFER_SIZE`), qui ne peut pas déborder. Au démarrage, le prompt vaut simplement `enseash % ` puisqu'aucune commande n'a encore tourné.

```c
int snprintf(char *str, size_t size, const char *format, ...); // écrit au plus size octets, '\0' compris
int WIFEXITED(int status);   int WEXITSTATUS(int status);      // fin normale / code de sortie
int WIFSIGNALED(int status); int WTERMSIG(int status);         // tué par un signal / numéro du signal
```

## Question 5 : temps d'exécution

On mesure avec `clock_gettime` et l'horloge `CLOCK_MONOTONIC`. Elle ne fait qu'avancer, contrairement à l'heure « murale » qui peut être corrigée (changement d'heure, synchronisation réseau) et fausser une durée.

Le chronomètre démarre juste **avant le `fork`** et s'arrête juste **après le `wait`**, pour compter toute la vie de la commande. Les deux instants sont des `struct timespec` (secondes + nanosecondes) : on soustrait les secondes d'un côté, les nanosecondes de l'autre, et on convertit en millisecondes. La durée est ensuite passée à `build_prompt`, qui l'ajoute au prompt dans les deux cas, terminaison normale ou signal : `[exit:0 | 10ms]`, `[sign:9 | 5ms]`.

```c
int clock_gettime(clockid_t clockid, struct timespec *tp); // tp reçoit { tv_sec, tv_nsec }
```

## Question 6 : commandes avec arguments

Jusqu'ici, la ligne entière était prise pour un nom de programme, donc `hostname -i` échouait. Il faut deux changements.

- **Découper la ligne** avec `strtok`, dans une fonction `parse_arguments`. Elle remplit un tableau de pointeurs qui désignent directement des morceaux du buffer d'entrée (pas de copie, pas d'allocation) et le termine par `NULL`, comme `exec` l'exige. La taille est bornée par `MAX_ARGS`, avec une case toujours réservée au `NULL`. On découpe *avant* le `fork` : si la ligne ne contient que des espaces, il n'y a aucune commande, on revient au prompt sans créer de processus.
- **Remplacer `execlp` par `execvp`**. La différence est la façon de passer les arguments : `execlp` les attend écrits un par un dans l'appel, donc en nombre fixé à la compilation, alors que `execvp` prend un tableau, dont la taille n'est connue qu'à l'exécution. C'est le seul des deux qui convient à un shell. Le `p` des deux signifie que le programme est cherché dans le `PATH`.

Limite assumée : les guillemets ne sont pas interprétés (`echo "a b"` donne deux arguments).

```c
char *strtok(char *str, const char *delim); // mot suivant ; NULL à partir du 2e appel pour continuer la même chaîne
int   execvp(const char *file, char *const argv[]); // argv se termine par NULL
```

## Question 7 : redirections `<` et `>`

Le programme lancé ne sait pas qu'il est redirigé : `ls` écrit toujours sur le descripteur 1 et `wc` lit toujours sur le 0. C'est donc au shell de changer ce vers quoi ces descripteurs pointent avant de lancer la commande. Le travail est réparti en deux fonctions, qui n'agissent pas au même endroit.

- **`extract_redirections`, dans le père, avant le `fork`.** Elle parcourt le tableau d'arguments, repère `<` et `>`, mémorise le mot qui suit comme nom de fichier, puis retire les deux mots du tableau. Ainsi `ls > filelist.txt` devient `{"ls", NULL}` : la commande ne reçoit jamais les symboles de redirection, qui ne concernent que le shell. On fait cette analyse avant le `fork` pour qu'une ligne invalide (`ls >` sans nom de fichier) soit refusée sans créer de processus. La comparaison utilise `strncmp` avec une taille de 2, ce qui impose une égalité exacte : `<` est reconnu, mais pas un mot comme `<<` ou `<fichier`.
- **`apply_redirections`, dans le fils, entre le `fork` et `execvp`.** Elle ouvre le fichier avec `open`, le branche sur l'entrée ou la sortie standard avec `dup2`, puis ferme le descripteur d'origine, devenu inutile. Le faire dans le fils est le point clé : le shell garde son propre clavier et son propre écran, et la redirection ne vaut que pour cette commande. Si `open` échoue (fichier à lire inexistant), le fils affiche l'erreur avec `perror` et se termine, ce qui donne `[exit:1]` dans le prompt.

Pour `>`, le fichier est ouvert avec `O_WRONLY | O_CREAT | O_TRUNC` : créé s'il n'existe pas, vidé s'il existe, comme dans un shell classique. Les droits à la création (`0644`) sont une constante nommée, comme les symboles `<` et `>` eux-mêmes. Les deux redirections peuvent être combinées (`sort < in.txt > out.txt`), et si un symbole est répété, c'est le dernier fichier qui est utilisé.

Les noms de fichiers sont remis à `NULL` à chaque tour de boucle, pour qu'une redirection ne se retrouve pas sur la commande suivante.

Limite assumée : le découpage se fait sur les espaces, donc `ls>fichier` (sans espaces) n'est pas reconnu. Les exemples du sujet en utilisent toujours.

```c
int open(const char *pathname, int flags, mode_t mode); // descripteur du fichier, -1 si erreur
int dup2(int oldfd, int newfd);                         // newfd devient une copie de oldfd
int close(int fd);                                      // libère le descripteur
```

---

# English version

# EnseaSH

A tiny shell written in C for the "Ensea in the Shell" project.
It reads a command, runs it, and shows in the prompt how it ended and how long it took.

The project is split into one file per question (`first_question.c` … `seventh_question.c`), each one starting from the previous one. To build the most advanced version:

```
gcc -Wall -Wextra seventh_question.c -o enseash
./enseash
```

---

## Question 1: welcome message and prompt

We only use `write` on `STDOUT_FILENO`, as required: `printf` buffers its output and does not mix well with `read` and `write`. For the length of the messages we rely on `strlen` instead of counting characters by hand, so changing a text can't leave us with a wrong or truncated length.

```c
ssize_t write(int fd, const void *buf, size_t count); // writes count bytes to fd
size_t  strlen(const char *s);                        // length of s, without the '\0'
```

## Question 2: the read - eval - print loop

The whole shell lives in a `terminal()` function, called by a minimal `main`. It is an infinite loop doing three things.

- **Read** with `read` on standard input, into a buffer whose size is a named constant (`INPUT_BUFFER_SIZE`). We read `size - 1` bytes so there is always room for a final `'\0'`.
- **Clean up** the line: `read` doesn't terminate the string and keeps the `'\n'` from the Enter key, so we remove it and add the `'\0'` ourselves. An empty line goes straight back to the prompt without starting any process.
- **Execute** with `fork` then `execlp` in the child, and `wait` in the parent. A child is needed because `exec` replaces the running program: called directly, it would make the shell disappear. If `execlp` fails (unknown command), we print the reason with `perror` and the child ends with `exit`, otherwise we would end up with two shells reading the keyboard.

```c
ssize_t read(int fd, void *buf, size_t count);  // bytes read, 0 at end of input, -1 on error
pid_t   fork(void);                             // 0 in the child, the child's PID in the parent
int     execlp(const char *file, const char *arg, ... /* (char *)NULL */);
pid_t   wait(int *wstatus);                     // blocks until a child ends
```

## Question 3: leaving the shell

Two ways out of the loop, both with a goodbye message:

- `read` returns `0` when there is nothing left to read, which is what **Ctrl+D** does. We print a newline before "Bye bye...", otherwise the message sticks to the prompt.
- The **`exit`** command is detected with a `strncmp` on the typed line, *before* creating any process: `exit` belongs to the shell itself, there is no program to run. The comparison covers the whole line, so `exitt` does not quit the shell. We use `strncmp` rather than `strcmp` to bound the read, as the subject asks.

```c
int strncmp(const char *s1, const char *s2, size_t n); // 0 if the first n characters are equal
```

## Question 4: exit code in the prompt

The prompt is no longer a fixed string: after each command, `build_prompt` rebuilds it from the `status` filled in by `wait`.

- `WIFEXITED` / `WEXITSTATUS` if the program ended normally, we print `[exit:N]`.
- `WIFSIGNALED` / `WTERMSIG` if it was killed by a signal, we print `[sign:N]`.

We use the macros from `sys/wait.h` instead of decoding the status bits by hand, because the layout of the status is system-specific. The text is written with `snprintf` into a fixed-size buffer (`PROMPT_BUFFER_SIZE`), which can't overflow. At startup the prompt is simply `enseash % ` since no command has run yet.

```c
int snprintf(char *str, size_t size, const char *format, ...); // writes at most size bytes, '\0' included
int WIFEXITED(int status);   int WEXITSTATUS(int status);      // normal end / exit code
int WIFSIGNALED(int status); int WTERMSIG(int status);         // killed by a signal / signal number
```

## Question 5: execution time

We measure with `clock_gettime` and the `CLOCK_MONOTONIC` clock. It only moves forward, unlike the wall-clock time, which can be adjusted (time change, network sync) and skew a duration.

The timer starts right **before the `fork`** and stops right **after the `wait`**, so it covers the whole life of the command. Both instants are `struct timespec` (seconds + nanoseconds): we subtract the seconds on one side, the nanoseconds on the other, and convert to milliseconds. The duration is then passed to `build_prompt`, which adds it to the prompt in both cases, normal exit or signal: `[exit:0 | 10ms]`, `[sign:9 | 5ms]`.

```c
int clock_gettime(clockid_t clockid, struct timespec *tp); // tp receives { tv_sec, tv_nsec }
```

## Question 6: commands with arguments

Until now the whole line was taken as a program name, so `hostname -i` failed. Two changes are needed.

- **Split the line** with `strtok`, in a `parse_arguments` function. It fills an array of pointers that point directly into pieces of the input buffer (no copy, no allocation) and ends it with `NULL`, as `exec` requires. The size is bounded by `MAX_ARGS`, with one slot always kept for the `NULL`. We split *before* the `fork`: if the line only contains spaces there is no command, so we go back to the prompt without creating a process.
- **Replace `execlp` with `execvp`**. The difference is how arguments are passed: `execlp` expects them written one by one in the call, so their number is fixed at compile time, whereas `execvp` takes an array whose size is only known at run time. Only the latter suits a shell. In both, the `p` means the program is looked up in the `PATH`.

Known limitation: quotes are not interpreted (`echo "a b"` gives two arguments).

```c
char *strtok(char *str, const char *delim); // next word; pass NULL from the 2nd call to go on with the same string
int   execvp(const char *file, char *const argv[]); // argv ends with NULL
```

## Question 7: redirections `<` and `>`

The launched program doesn't know it is being redirected: `ls` always writes to descriptor 1 and `wc` always reads from 0. So it is up to the shell to change what these descriptors point to before running the command. The work is split into two functions, which don't act in the same place.

- **`extract_redirections`, in the parent, before the `fork`.** It walks through the argument array, spots `<` and `>`, remembers the word that follows as the file name, then removes both words from the array. So `ls > filelist.txt` becomes `{"ls", NULL}`: the command never receives the redirection symbols, which only concern the shell. We do this analysis before the `fork` so that an invalid line (`ls >` with no file name) is rejected without creating a process. The comparison uses `strncmp` with a size of 2, which forces an exact match: `<` is recognised, but a word like `<<` or `<file` is not.
- **`apply_redirections`, in the child, between the `fork` and `execvp`.** It opens the file with `open`, plugs it onto standard input or output with `dup2`, then closes the original descriptor, which is no longer needed. Doing it in the child is the key point: the shell keeps its own keyboard and screen, and the redirection only applies to that one command. If `open` fails (a file to read doesn't exist), the child prints the error with `perror` and exits, which gives `[exit:1]` in the prompt.

For `>`, the file is opened with `O_WRONLY | O_CREAT | O_TRUNC`: created if missing, emptied if it exists, like in a regular shell. The creation permissions (`0644`) are a named constant, as are the `<` and `>` symbols themselves. Both redirections can be combined (`sort < in.txt > out.txt`), and if a symbol is repeated, the last file is the one used.

The file names are reset to `NULL` at each loop turn, so a redirection never leaks onto the next command.

Known limitation: the line is split on spaces, so `ls>file` (without spaces) is not recognised. The examples in the subject always use spaces.

```c
int open(const char *pathname, int flags, mode_t mode); // file descriptor, -1 on error
int dup2(int oldfd, int newfd);                         // newfd becomes a copy of oldfd
int close(int fd);                                      // releases the descriptor
```
