# 2627_Programmation_Systeme_Wantiez_Oussadi

# TP de synthèse - ENSEA in the Shell

**Auteurs :** Hugo WANTIEZ, Mebarek OUSSADI

**Objectifs :** Réaliser un micro shell, affichant les codes de sortie et les temps d’exécution
des programmes lancés.

## Avancement

Q7 : Redirections vers `stdin` et `stdout` avec `<` et `>`

## Compilation et exécution

```
gcc -Wall -Wextra -o enseash enseash.c
./enseash
```

## Exemple d'utilisation

```
$ ./enseash
Bienvenue dans le Shell ENSEA.
Pour quitter, tapez 'exit'.
enseash % date
ven. 18 déc. 2026 10:19:59 CET
enseash [exit:0|1ms] % false
enseash [exit:1|1ms] % command_error
Command not found
enseash [exit:1|0ms] % ls -l /tmp
...
enseash [exit:0|2ms] % sleep 2
enseash [exit:0|2002ms] % ls > filelist.txt
enseash [exit:0|3ms] % wc -l < filelist.txt
44
enseash [exit:0|2ms] % cat
autre terminal : pkill -9 cat
enseash [sign:9|8213ms] % exit
Bye bye...
$
```

## Fonctionnement

Le programme est une boucle REPL (read–eval–print loop) qui répète :

1. afficher le prompt (qui dépend du résultat de la commande précédente) ;
2. lire la commande tapée (`read`) ;
3. découper la ligne en mots et repérer les redirections `<` et `>` ;
4. l'exécuter dans un processus fils (`fork` + `execlp`) ;
5. attendre la fin du fils (`wait`), récupérer son statut et en déduire le prochain prompt.

### Fonctions principales

| Fonction | Rôle |
|----------|------|
| `display` | Écrit un message sur la sortie standard avec `write`. |
| `read_command` | Lit la ligne saisie et remplace le `'\n'` final par `'\0'`. Renvoie `0` sur `<ctrl>+d`. |
| `parse_command` | Découpe la ligne en mots (programme puis arguments) dans un tableau `argv` terminé par `NULL`. |
| `is_token` | Indique si un mot est exactement un symbole donné (`<` ou `>`). |
| `extract_redirections` | Repère `<` et `>`, mémorise les noms de fichiers qui les suivent et retire ces mots de `argv`. |
| `redirect_to_file` | Ouvre un fichier (`open`) et le branche sur `stdin` ou `stdout` (`dup2`), puis ferme le descripteur en trop (`close`). |
| `elapsed_ms` | Calcule la durée entre deux instants, en millisecondes. |
| `execute_command` | `fork`, `execlp` dans le fils, `wait` dans le père. Renvoie le statut du fils. |
| `build_prompt` | Construit le prompt `enseash [exit:N] %` ou `enseash [sign:N] %` à partir du statut. |
| `main` | Boucle REPL, gestion de `exit`, de `<ctrl>+d` et des lignes vides. |

### Choix de conception

- **Code de retour et signal (Q4)** : le statut renvoyé par `wait` est décodé avec les macros de
  `<sys/wait.h>` : `WIFEXITED` / `WEXITSTATUS` pour une terminaison normale,
  `WIFSIGNALED` / `WTERMSIG` pour une terminaison par signal. Le prompt est reconstruit après
  chaque commande ; au démarrage, le prompt simple `enseash % ` est utilisé.
- **Temps d'exécution (Q5)** : `clock_gettime(CLOCK_MONOTONIC)` est appelé juste avant le `fork` et juste après le `wait`.
  La durée est convertie en millisecondes par `elapsed_ms`.
- **Commandes avec arguments (Q6)** : la ligne est découpée en mots avec `strtok`.
  Le tableau `argv` ainsi obtenu est transmis à `execvp`, qui cherche le programme dans le `PATH`.
  Le nombre de mots est limité par `MAX_ARGS`, et une case est toujours réservée à `NULL`.
- **Redirections (Q7)** : elles sont appliquées dans le fils, entre le `fork` et l'`execvp`, pour que le shell
  garde sa propre entrée et sa propre sortie.
- **Formatage du prompt** : `snprintf` est utilisé uniquement pour écrire dans un tampon
  bornée (`MAX_PROMPT_SIZE`). L'affichage lui-même passe toujours par `write` (via `display`),
  donc il n'y a pas de mélange entre `printf` et `read`/`write`.
- **`exit` traité par le shell** : la commande `exit` est testée avant `execute_command`. Lancée dans un
  fils, elle ne termine que le fils.
- **Chaînes** : fonctions `strn...` (`strnlen`, `strncpy`, `strncmp`).
- **Constantes** : tailles, messages et formats de prompt sont des `#define` nommés.
