// Caroline VS Simulateur : que saurait le modele, a la place d'un villageois,
// au 3e conseil (apres 3 nuits), avec les seuls votes et morts ?
#include <cstdio>
#include "loup_garou.hpp"

namespace {

constexpr int N = 15, K = 5, NB_PARTIES = 4000;

struct mesures {
  int parties = 0;
  double premier = 0;  // son 1er suspect est un loup
  double deux = 0;     // ses 2 premiers suspects sont des loups
  double pmax = 0;     // probabilite qu'il donne a son 1er suspect
  double certain = 0;  // cette probabilite depasse 95 %
};

class partie {
  public:
    partie(std::mt19937& g, double lambda_reel)
        : rng(g), lambda(lambda_reel),
          modele(std::vector<float>(N * N, 0.3f), {N, N}, K) {
      std::vector<int> ordre;
      for (int i = 0; i < N; ++i) vivants.push_back(i);
      ordre = vivants;
      std::shuffle(ordre.begin(), ordre.end(), rng);
      for (int k = 0; k < K; ++k) equipe |= 1u << ordre[k];
      moi = ordre[K];  // le villageois observateur, jamais tue ici
    }

    // Joue 3 nuits et 3 votes ; false si la partie finit avant
    bool jouer_jusqu_au_3e_conseil() {
      for (int tour = 1; tour <= 3; ++tour) {
        std::vector<int> cibles;
        for (int i : vivants)
          if (!loup(i) && i != moi) cibles.push_back(i);
        tuer('n', tirer(cibles));
        if (finie()) return false;

        std::vector<int> voix = voter();
        if (tour == 3) break;  // on juge avant l'elimination

        int max = 0;
        for (int i : vivants)
          if (i != moi) max = std::max(max, voix[i]);
        std::vector<int> ex_aequo;
        for (int i : vivants)
          if (i != moi && voix[i] == max) ex_aequo.push_back(i);
        tuer('c', tirer(ex_aequo));
        if (finie()) return false;
      }
      return true;
    }

    void mesurer(mesures& m) {
      // Le villageois sait qu'il n'est pas loup : on ecarte les equipes avec lui
      std::vector<double> proba(N, 0);
      double total = 0;
      for (const auto& e : modele.top(100000)) {  // toutes les equipes
        if ((e.second >> moi) & 1u) continue;
        total += e.first;
        for (int i = 0; i < N; ++i)
          if ((e.second >> i) & 1u) proba[i] += e.first;
      }

      std::vector<std::pair<double, int>> suspects;  // {proba, joueur}
      for (int i : vivants) {
        if (i == moi) continue;
        suspects.push_back({proba[i] / total, i});
      }
      std::shuffle(suspects.begin(), suspects.end(), rng);  // egalites au hasard
      std::stable_sort(suspects.begin(), suspects.end(),
                       [](const auto& a, const auto& b) { return a.first > b.first; });

      m.parties += 1;
      m.premier += loup(suspects[0].second);
      m.deux += loup(suspects[0].second) && loup(suspects[1].second);
      m.pmax += suspects[0].first;
      m.certain += suspects[0].first > 0.95;
    }

  private:
    std::mt19937& rng;
    double lambda;
    config::game_config modele;  // ne connait pas la vraie equipe
    std::vector<int> vivants;
    std::uint32_t equipe = 0;    // la verite
    int moi = 0;

    bool loup(int i) const { return (equipe >> i) & 1u; }

    int tirer(const std::vector<int>& v) {
      return v[std::uniform_int_distribution<size_t>(0, v.size() - 1)(rng)];
    }

    void tuer(char type, int v) {
      modele.observe(type, v);
      vivants.erase(std::find(vivants.begin(), vivants.end(), v));
    }

    bool finie() const {
      int loups = 0;
      for (int i : vivants) loups += loup(i);
      return loups == 0 || 2 * loups >= static_cast<int>(vivants.size());
    }

    // Tous les vivants votent ; renvoie le nombre de voix par joueur
    std::vector<int> voter() {
      std::vector<int> voix(N, 0);
      for (int i : vivants) {
        std::vector<double> poids;
        for (int k : vivants)
          poids.push_back(k == i ? 0.0 : (loup(i) && loup(k) ? lambda : 1.0));
        int j = vivants[std::discrete_distribution<int>(poids.begin(), poids.end())(rng)];
        modele.observe('v', i, j);
        ++voix[j];
      }
      return voix;
    }
};

}  // namespace

int main() {
  std::mt19937 rng(7);
  mesures m;
  for (int s = 0; s < NB_PARTIES; ++s) {
    partie p(rng, 0.3);
    if (p.jouer_jusqu_au_3e_conseil()) p.mesurer(m);
  }
  double pct = 100.0 / m.parties;

  // La colonne Caroline est saisie a la main : c'est une seule partie observee
  std::printf("%-30s | %-20s | Simulateur (%d parties)\n", "Au 3e conseil", "Caroline", m.parties);
  std::printf("%-30s | %-20s | %.1f %% des parties\n", "Certitude sur un loup", "oui (Franck)", pct * m.certain);
  std::printf("%-30s | %-20s | %.0f %% en moyenne\n", "Confiance dans le 1er suspect", "certaine", pct * m.pmax);
  std::printf("%-30s | %-20s | %.0f %% des parties\n", "1er suspect : un loup", "oui", pct * m.premier);
  std::printf("%-30s | %-20s | %.0f %% des parties\n", "2 premiers suspects : loups", "non tranche (Douce)", pct * m.deux);
}
