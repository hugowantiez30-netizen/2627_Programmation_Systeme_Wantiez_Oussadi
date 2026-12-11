# 2627_Programmation_Systeme_Wantiez_Oussadi

# TP de synthèse - ENSEA in the Shell

**Auteurs :** Hugo WANTIEZ, Mebarek OUSSADI

**Objectifs :** Réaliser un micro shell, affichant les codes de sortie et les temps d’exécution
des programmes lancés.

## Avancement

Q4 : Affichage du code de retour ou du signal dans le prompt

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
ven. 11 déc. 2026 10:19:59 CET
enseash [exit:0] % false
enseash [exit:1] % command_error
Command not found
enseash [exit:1] % cat
autre terminal : pkill -9 cat
enseash [sign:9] % exit
Bye bye...
$
```

## Fonctionnement

Le programme est une boucle REPL (read–eval–print loop) qui répète :

1. afficher le prompt (qui dépend du résultat de la commande précédente) ;
2. lire la commande tapée (`read`) ;
3. l'exécuter dans un processus fils (`fork` + `execlp`) ;
4. attendre la fin du fils (`wait`), récupérer son statut et en déduire le prochain prompt.

### Fonctions principales

| Fonction | Rôle |
|----------|------|
| `display` | Écrit un message sur la sortie standard avec `write`. |
| `read_command` | Lit la ligne saisie et remplace le `'\n'` final par `'\0'`. Renvoie `0` sur `<ctrl>+d`. |
| `execute_command` | `fork`, `execlp` dans le fils, `wait` dans le père. Renvoie le statut du fils. |
| `build_prompt` | Construit le prompt `enseash [exit:N] %` ou `enseash [sign:N] %` à partir du statut. |
| `main` | Boucle REPL, gestion de `exit`, de `<ctrl>+d` et des lignes vides. |

### Choix de conception

- **Code de retour et signal (Q4)** : le statut renvoyé par `wait` est décodé avec les macros de
  `<sys/wait.h>` : `WIFEXITED` / `WEXITSTATUS` pour une terminaison normale,
  `WIFSIGNALED` / `WTERMSIG` pour une terminaison par signal. Le prompt est reconstruit après
  chaque commande ; au démarrage, le prompt simple `enseash % ` est utilisé.
- **Formatage du prompt** : `snprintf` est utilisé uniquement pour écrire dans un tampon
  bornée (`MAX_PROMPT_SIZE`). L'affichage lui-même passe toujours par `write` (via `display`),
  donc il n'y a pas de mélange entre `printf` et `read`/`write`.
- **`exit` traité par le shell** : la commande `exit` est testée avant `execute_command`. Lancée dans un
  fils, elle ne termine que le fils.
- **Chaînes** : fonctions `strn...` (`strnlen`, `strncpy`, `strncmp`).
- **Constantes** : tailles, messages et formats de prompt sont des `#define` nommés.
