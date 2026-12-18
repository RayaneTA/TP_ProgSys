# enseash — micro-shell ENSEA

TP de synthèse de Programmation Système (ENSEA, 2A Majeure Informatique).

Binôme : Rayane TAOUSSI et Chakib DAHMANI

`enseash` est un micro-shell écrit en C. Il lance les commandes tapées par l'utilisateur, puis affiche dans le prompt leur code de retour et leur temps d'exécution. Conformément au sujet, il repose uniquement sur des appels système POSIX (`read`, `write`, `fork`, `execvp`, `wait`, `clock_gettime`, `open`, `dup2`, `close`, `pipe`, `waitpid`), sans `printf` ni `system`.

## Compiler et lancer

```bash
make          # compile la dernière question (src/enseash_q8.c)
make run      # compile puis lance ./enseash
make Q=4      # compile une question précédente
make clean
```

## Organisation du dépôt

- `src/enseash_qN.c` : un fichier par question. Chaque fichier part d'une copie du précédent, ce qui permet de relancer n'importe quelle étape avec `make Q=N`.
- Un commit par question (`Qn: ...`) et un tag `qN` sur la version finale de chaque question.

## Avancement

| Question | Fonctionnalité | État |
|---|---|---|
| Q1 | Message d'accueil et prompt `enseash % ` | fait |
| Q2 | Lecture et exécution d'une commande simple | fait |
| Q3 | Sortie avec `exit` ou Ctrl+D (`Bye bye...`) | fait |
| Q4 | Code de retour ou signal dans le prompt (`[exit:0]`, `[sign:9]`) | fait |
| Q5 | Temps d'exécution (`[exit:0\|10ms]`) | fait |
| Q6 | Commandes avec arguments | fait |
| Q7 | Redirections `<` et `>` | fait |
| Q8 | Pipe `\|` | fait |
| Q9 | Arrière-plan `&` | non réalisée |

## Fonctionnement, question par question

### Q1 — Message d'accueil

Le shell affiche le message de bienvenue puis le prompt avec `write` sur la sortie standard. Toutes les écritures passent par une seule fonction, `write_string(fd, message)`, qui calcule la longueur avec `strnlen` et vérifie le retour de `write`. Elle sert aussi bien pour `STDOUT_FILENO` que pour les messages d'erreur sur `STDERR_FILENO`.

### Q2 — Boucle REPL

Le cœur du shell est une boucle : afficher le prompt, lire une ligne, l'exécuter, recommencer.

- `read_command` lit la ligne avec `read` et remplace le `'\n'` de la touche Entrée par `'\0'`, ce qui donne une chaîne C utilisable.
- `execute_command` crée un processus fils avec `fork`. Le fils se remplace par la commande grâce à `exec`. S'il échoue, il affiche `Command not found` et se termine avec le code 127, comme bash.
- Le père attend la fin du fils avec `wait` avant de réafficher le prompt.

Le `fork` est indispensable : sans lui, `exec` remplacerait le shell lui-même, qui disparaîtrait après la première commande.

### Q3 — Sortie avec `exit` ou Ctrl+D

`exit` n'est pas un programme. C'est pourquoi le shell le reconnaît lui-même avec `strncmp`, avant tout `fork`. Ctrl+D, de son côté, ferme l'entrée : `read` renvoie alors 0. Dans les deux cas, on sort de la boucle et `Bye bye...` est affiché une seule fois.

```
enseash % exit
Bye bye...
$
```

### Q4 — Code de retour ou signal

`execute_command` renvoie le `status` rempli par `wait`. Cet entier ne contient pas directement le code de retour, il faut le décoder avec les macros de `<sys/wait.h>` :

- `WIFEXITED` / `WEXITSTATUS` si la commande s'est terminée normalement → `[exit:N]` ;
- sinon, la commande a été tuée par un signal, dont `WTERMSIG` donne le numéro → `[sign:N]`.

Comme `printf` est interdit, `write_number` convertit le nombre en texte : elle s'appelle elle-même sur `number / 10` pour écrire les premiers chiffres, puis écrit le dernier (`'0' + number % 10`).

```
enseash % true
enseash [exit:0] % false
enseash [exit:1] % nimportequoi
Command not found
enseash [exit:127] % cat
enseash [sign:9] %
```

(Pour le signal, `cat` a été tué depuis un autre terminal avec `pkill -9 cat`.)

### Q5 — Temps d'exécution

On relève l'heure avec `clock_gettime` juste avant `execute_command`, puis juste après. La différence, convertie en millisecondes (secondes × 1000 + nanosecondes / 1 000 000), s'affiche après le code de retour.

Nous utilisons `CLOCK_MONOTONIC` plutôt que `CLOCK_REALTIME`. En effet, l'heure système peut être modifiée pendant la mesure, alors qu'une horloge monotone ne recule jamais. La durée reste donc toujours juste.

```
enseash % true
enseash [exit:0|2ms] % cat
enseash [sign:9|533ms] %
```

(`cat` a tourné environ une demi-seconde avant d'être tué par `pkill -9 cat`.)

### Q6 — Commandes avec arguments

Jusqu'ici, `hostname -i` était cherché comme un programme nommé « hostname -i ». `split_command` découpe donc la ligne en mots avec `strtok` et range un pointeur vers chaque mot dans le tableau `args`, terminé par `NULL`. `execvp(args[0], args)` lance ensuite le premier mot comme programme, avec tous les mots comme arguments.

Le `NULL` final est indispensable, car `execvp` ne reçoit pas le nombre d'arguments : il lit le tableau jusqu'à le rencontrer. Le découpage a aussi deux effets de bord utiles : une ligne faite uniquement d'espaces ne lance rien, et `exit   ` est reconnu.

```
enseash % hostname -i
127.0.1.1
enseash [exit:0|2ms] % sleep 1
enseash [exit:0|1039ms] % ls -l Makefile
-rw-r--r-- 1 rayan rayan 302 Dec 17 10:35 Makefile
enseash [exit:0|3ms] % exit
Bye bye...
```

### Q7 — Redirections `<` et `>`

`ls > filelist.txt` doit écrire dans un fichier au lieu de l'écran, et `wc -l < filelist.txt` doit lire un fichier au lieu du clavier. Un programme écrit toujours sur le descripteur 1 (stdout) et lit sur le descripteur 0 (stdin) : il suffit donc de changer ce vers quoi pointent ces descripteurs, sans toucher au programme lancé.

C'est le fils qui s'en charge, juste avant `execvp`, dans `apply_redirections`. Pour chaque `<` ou `>` trouvé dans `args`, `redirect_to_file` ouvre le fichier avec `open` (lecture seule pour `<` ; écriture, création et remise à zéro pour `>`), puis `dup2(file, STDIN_FILENO)` ou `dup2(file, STDOUT_FILENO)` fait pointer stdin ou stdout vers ce fichier. Le descripteur d'origine est ensuite fermé, car il ne sert plus. Enfin, `args` est coupé (`NULL`) juste avant le premier symbole : `execvp` ne reçoit que la commande et ses arguments, jamais `>` ni le nom du fichier.

Comme tout se passe dans le fils, le shell garde son propre stdout : le prompt suivant s'affiche bien à l'écran. Les deux redirections peuvent se combiner (`sort < a.txt > b.txt`). En cas de problème (fichier introuvable, nom de fichier ou commande manquant), un message s'affiche et le fils s'arrête avec le code 1, comme dans bash.

```
enseash % ls > filelist.txt
enseash [exit:0|4ms] % wc -l < filelist.txt
41
enseash [exit:0|7ms] % wc -l < nofile
Error: cannot open file
enseash [exit:1|0ms] % exit
Bye bye...
```

### Q8 — Pipe `|`

Dans `ls | wc -l`, la sortie de `ls` doit devenir l'entrée de `wc`. L'appel `pipe` crée un tuyau dans le noyau, avec deux descripteurs : un bout pour écrire et un bout pour lire. Ce qui est écrit d'un côté peut être lu de l'autre.

`execute_line` cherche d'abord un `|` dans `args` (`find_pipe`). S'il n'y en a pas, la commande est lancée comme avant. Sinon, `args` est coupé en deux à la place du `|` : `left` (`ls`) et `right` (`wc -l`). `execute_pipeline` crée alors le tuyau et lance un fils pour chaque côté avec `start_pipe_side` :

- le fils de gauche branche sa sortie standard sur le bout d'écriture : `dup2(pipe_ends[1], STDOUT_FILENO)` ;
- le fils de droite branche son entrée standard sur le bout de lecture : `dup2(pipe_ends[0], STDIN_FILENO)`.

Chaque fils ferme ensuite les deux bouts d'origine, puis devient sa commande avec `run_in_child`. Cette fonction applique aussi les redirections de Q7 avant `execvp`, si bien que `sort < a.txt | head -2 > b.txt` fonctionne.

Le shell ferme lui aussi ses deux bouts. C'est indispensable : `wc` ne voit la fin de son entrée que lorsque plus personne ne tient le bout d'écriture. Si le shell le gardait ouvert, `wc` attendrait sans fin. Le shell attend ensuite les deux fils avec `waitpid`, pour qu'aucun ne reste zombie. Comme dans bash, le prompt affiche le code de retour de la commande de droite.

```
enseash % ls | wc -l
7
enseash [exit:0|5ms] % ls | grep enseash
enseash
enseash [exit:0|6ms] % ls |
Error: missing command before or after |
enseash % exit
Bye bye...
```

## Choix d'implémentation

- **Aucun nombre magique.** Les textes, tailles, codes de retour et caractères spéciaux (`'\n'`, `'\0'`, `-1`) sont des `#define`. Ainsi, `if (pid == CHILD_PID)` se lit sans avoir à se souvenir que `fork` renvoie 0 dans le fils.
- **Chaque appel système est vérifié**, `write` et `wait` compris. Si `write` échoue, plus rien ne peut être affiché : le shell s'arrête avec `_exit`.
- **Les erreurs vont sur la sortie d'erreur** (`STDERR_FILENO`), pour ne pas se mélanger avec la sortie normale.
- **Des fonctions courtes, une par rôle** : lire (`read_command`), découper (`split_command`), rediriger (`apply_redirections`, `redirect_to_file`), exécuter (`execute_line`, `execute_command`, `execute_pipeline`), afficher (`display_prompt`, `write_number`). `main` se contente d'enchaîner les étapes.
- **Un code volontairement simple**, lisible ligne par ligne, plutôt que le plus compact possible.

## Difficultés rencontrées

- **Le dernier caractère coupé.** Notre première version retirait toujours le dernier caractère lu, en supposant que c'était un `'\n'`. Avec une entrée sans retour à la ligne final, la commande perdait sa dernière lettre. Nous vérifions désormais que ce caractère est bien un `'\n'` avant de le retirer.
- **Ctrl+D et l'affichage.** Ctrl+D ne produit aucun retour à la ligne, si bien que `Bye bye...` se retrouvait collé au prompt. Un `"\n"` est donc écrit avant de quitter.
- **Le `status` de `wait`.** Afficher `status` tel quel donnait 256 pour un `exit(1)`, car le code de retour est stocké dans les bits 8 à 15. Les macros `WIFEXITED` et `WEXITSTATUS` règlent le problème.
- **Afficher un nombre sans `printf`.** Il a fallu écrire la conversion entier → texte nous-mêmes, chiffre par chiffre.

## Limites connues

- **Taille des lignes.** Une ligne fait au plus 127 caractères (`MAX_COMMAND_LEN`) et 31 mots (`MAX_ARGS`). Au-delà de 31 mots, un message d'erreur s'affiche et rien n'est lancé.
- **Lecture d'une ligne par `read`.** Le shell suppose qu'un appel à `read` renvoie une seule ligne. C'est le cas au clavier, mais pas forcément si plusieurs lignes arrivent d'un coup par un tube (`echo -e "ls\ndate" | ./enseash`).
- **Ce que mesure le temps.** La durée inclut la création du fils et l'attente, vue depuis le shell. La question 9 prévoyait de l'affiner avec `wait4`.
- **Redirections séparées par des espaces.** `<` et `>` doivent être des mots à part (`ls > f.txt`) : `ls>f.txt` n'est pas reconnu. `>>` (ajout en fin de fichier) n'est pas géré.
- **Un seul pipe par ligne.** `ls | sort | head` n'est pas géré : seul le premier `|` sépare deux commandes, le second est transmis comme argument à `sort`.
- **Question non traitée.** La question 9 (arrière-plan) n'a pas été réalisée.

## Conclusion

Ce TP nous a fait manipuler concrètement le cycle de vie d'un processus sous Unix. `fork` crée le fils, `exec` le transforme en commande, `wait` permet au père de récupérer son code de retour. Les redirections et le pipe nous ont montré le rôle des descripteurs de fichiers : en les rebranchant avec `dup2` entre `fork` et `exec`, on change ce que lit ou écrit une commande sans modifier la commande elle-même. Construire le shell question par question, avec un fichier et un commit à chaque étape, nous a permis de valider chaque brique avant de passer à la suivante.
