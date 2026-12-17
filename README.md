# enseash — micro-shell ENSEA

TP de synthèse de Programmation Système (ENSEA, 2A Majeure Informatique).

Binôme : Rayane TAOUSSI et Chakib DAHMANI

`enseash` est un micro-shell en C qui lance des commandes et affiche leur code de retour, puis leur temps d'exécution.
Il utilise uniquement les appels système POSIX (`read`, `write`, `fork`, `execvp`, `wait`, `clock_gettime`…), sans `printf` ni `system`.

## Compiler et lancer

```bash
make          # compile la dernière question (enseash_q6.c)
make run      # compile puis lance ./enseash
make Q=2      # compile une question précédente
make clean
```

## Organisation

- Un fichier par question : `src/enseash_qN.c`. Chaque fichier part d'une copie du précédent.
- Un commit par question (`Qn: ...`) et un tag `qN` sur la version finale de chaque question.

## Avancement

| Question | Fonctionnalité | État |
|---|---|---|
| Q1 | Message d'accueil et prompt `enseash % ` | fait |
| Q2 | Lecture et exécution d'une commande simple | fait |
| Q3 | Sortie avec `exit` ou Ctrl+D (`Bye bye...`) | fait |
| Q4 | Code de retour ou signal dans le prompt (`[exit:0]`, `[sign:9]`) | fait |
| Q5 | Temps d'exécution (`[exit:0\|10ms]`) | fait |
| Q6 | Commandes avec arguments (`hostname -i`) | fait |
| Q7 | Redirections `<` et `>` | à venir |
| Q8 | Pipe `\|` | à venir |
| Q9 | Arrière-plan `&` | à venir |

Le compte rendu détaillé sera ajouté à ce README à la fin du TP.
