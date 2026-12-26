# Loup-garou : trouver les loups avec les votes
 
## Pourquoi ce projet
 
Après avoir regardé le début de la saison 3 de Loups-Garous sur Canal+, j'ai été surpris et déçu par le plan de Joseph : créer des matrices 3×3 avec des caractéristiques subjectives sur les joueurs, puis faire des produits entre eux pour essayer de trouver les loups. J'ai trouvé ça pas optimal et discriminatoire 🤣
 
Le jeu fournit pourtant des informations factuelles, les votes de l'assemblée et les éliminations, qui permettent de rendre nos choix plus raisonnables. Je présente donc une approche qui suit les votes depuis le début de la partie et évalue toutes les équipes de loups possibles. Le loup blanc n'existe pas dans mon jeu, mais un loup peut quand même voter contre un autre : un facteur λ pondère ces votes entre loups. Une simulation mesure ensuite si l'on retrouve les loups en se demandant **qui évite de voter contre qui**.
 
Piste non encore implémentée : **qui vote souvent avec qui contre la même personne**.
 
## Le jeu
 
```mermaid
flowchart LR
    A["☀️ Jour<br/>les vivants votent"] --> B["⚖️ Élimination<br/>du plus voté"]
    B --> C{"Partie finie ?"}
    C -- non --> D["🌙 Nuit<br/>les loups tuent un villageois"]
    D --> A
    C -- oui --> E["🏁 Fin"]
```
 
Le village gagne quand il n'y a plus de loups. Les loups gagnent quand ils sont au moins aussi nombreux que les villageois.
 
## Objectif
 
Trouver l'ensemble T des loups le plus tôt possible.
 
| Symbole | Sens |
|---|---|
| N | nombre de joueurs (15 dans la simulation) |
| K | nombre de loups (5 dans la simulation, réglable ; K < N/2) |
| T | ensemble des loups |
| r | numéro du tour |
| V(r) | joueurs vivants au tour r |
| W | matrice N×N des poids : W(i,k) = λ pour le vote d'un loup i contre un complice k |
 
La matrice W ne compte pas les votes : chaque vote met directement à jour le score des équipes.
 
## Modèle
 
Au départ, toutes les équipes sont équiprobables : P(T) = 1 / C(N,K), soit 1/3003.
 
Probabilité d'un vote de i contre j, si T est l'équipe des loups :
 
    P(i vote j | T) = w(i,j) / Σ w(i,v),  pour v dans V(r) \ {i}
 
    w(i,j) = λ si i et j sont dans T, 1 sinon
 
```mermaid
flowchart LR
    L1(("Loup A")) -- "poids λ = 0,3" --> L2(("Loup B"))
    L1 -- "poids 1" --> V1(("Villageois C"))
    V2(("Villageois D")) -- "poids 1" --> L1
```
 
Hypothèses : les votes sont indépendants, un villageois vote uniformément, un loup évite ses complices (λ ∈ ]0,1]) et les loups tuent un villageois au hasard. Il n'y a pas de rôles spéciaux.
 
La probabilité qu'un joueur soit loup est la somme des probabilités des équipes qui le contiennent.
 
## La simulation
 
La première version arrêtait les parties après 1, 2 ou 4 votes. La version actuelle les joue jusqu'à la fin et mesure le modèle après chaque vote, sur 5000 parties par valeur de λ. Le modèle ne voit pas les rôles des morts.
 
### Mesures
 
- **tour** : nombre de votes du village vus par le modèle.
- **λ réel** : comportement des loups simulés. À 0,3 ils évitent de se viser, à 1,0 ils votent comme des villageois. Le modèle suppose toujours 0,3.
- **top1** : part des parties où l'équipe classée première est exactement la bonne.
- **top3** : part des parties où la bonne équipe est parmi les 3 premières.
- **loups trouvés** : part moyenne des vrais loups présents dans la première équipe.
- **hasard** (référence) : top1 0,03 %, top3 0,1 %, loups trouvés 33,3 %.
 
### Résultats
 
| Tour | Parties (0,3 / 1,0) | top1 (0,3 / 1,0) | top3 (0,3 / 1,0) | loups trouvés (0,3 / 1,0) |
|---|---|---|---|---|
| 1 | 5000 / 5000 | 0,1 / 0,0 % | 0,3 / 0,0 % | 34,6 / 33,0 % |
| 2 | 5000 / 5000 | 0,7 / 0,0 % | 2,1 / 0,1 % | 40,8 / 35,7 % |
| 3 | 5000 / 5000 | 3,8 / 0,1 % | 9,1 / 0,3 % | 51,5 / 39,2 % |
| 4 | 2681 / 3882 | 8,9 / 0,3 % | 19,2 / 0,7 % | 56,6 / 41,4 % |
| 5 | 1157 / 2485 | 15,5 / 0,3 % | 29,8 / 0,8 % | 64,1 / 46,8 % |
| 6 | 437 / 1416 | 25,9 / 1,0 % | 44,6 / 2,8 % | 73,3 / 53,3 % |
| 7 | 146 / 667 | 30,1 / 1,6 % | 59,6 / 6,6 % | 78,6 / 59,8 % |
 
## Comparaison avec une joueuse : Caroline
 
Dans l'épisode sorti le vendredi 25 décembre, au 3e conseil et après trois victimes des loups, Caroline identifie un loup (Franck) avec certitude et hésite sur Douce.
 
On met le simulateur dans la tête d'un villageois au même stade (15 joueurs, 5 loups, 10 survivants, λ = 0,3). Sur 4000 parties lancées, 1773 arrivent jusque-là.
 
| Au 3e conseil | Caroline (1 partie) | Simulateur (1773 parties) |
|---|---|---|
| Certitude sur un loup (> 95 %) | oui (Franck) | jamais |
| Confiance dans le 1er suspect | certaine | 70 % en moyenne |
| Le 1er suspect est un loup | oui | dans 69 % des parties |
| Les 2 premiers suspects sont des loups | non tranché (Douce) | dans 42 % des parties |
 
Sur cette partie, Caroline va plus loin que le simulateur. Son premier suspect est souvent le bon, mais il ne peut jamais l'affirmer : les votes permettent de soupçonner, pas de prouver. La certitude de Caroline s'appuie donc sur autre chose que ce qu'il observe, comme les discussions, les comportements, les indices ou les pouvoirs du jeu.
 
La comparaison reste indicative : une seule partie réelle, des règles simplifiées, et des loups simulés qui se comportent comme le modèle le suppose. Le simulateur peut compléter l'intuition d'un joueur, pas la remplacer.
 
## Limites
 
- Les parties simulées suivent les hypothèses du modèle : les résultats sont optimistes par rapport à de vraies parties.
- Les derniers tours ne concernent que les parties les plus longues.
- Les défenses, les accusations et les votes groupés ne sont pas pris en compte.
 
## Compilation et exécution
 
Le modèle est dans `loup_garou.hpp`.
 
Simulation :
 
    g++ -std=c++17 -O2 loup_garou.cpp -o lg && ./lg
 
Comparaison avec Caroline :
 
    g++ -std=c++17 -O2 caroline_vs_simulateur.cpp -o cvs && ./cvs
 