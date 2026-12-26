#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <limits>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

namespace config {

class game_config {
  private:
    // W(i,k) : poids qu'un loup i donne au vote contre son complice k (lambda)
    class game_matrix {
      private:
        int size;
        std::vector<float> data;
      public:
        game_matrix(const std::vector<float>& d, const std::vector<int>& shape) : data(d) {
          if (shape.size() != 2 || shape[0] != shape[1] || shape[0] < 3 || shape[0] > 25)
            throw std::invalid_argument("shape attendue : {N, N}, 3 <= N <= 25");
          size = shape[0];
          if (data.size() != static_cast<size_t>(size) * size)
            throw std::invalid_argument("data doit contenir N*N valeurs");
          for (float x : data)
            if (!(x > 0.f)) throw std::invalid_argument("les poids doivent etre > 0");
        }
        int n() const { return size; }
        double operator()(int i, int k) const { return data[i * size + k]; }
    };

    struct team { std::uint32_t mask; double logl; };

    game_matrix W;
    const int N;
    const int K;
    int r = 1;                  // numero du tour (incremente a chaque nuit)
    std::unordered_set<int> V;  // vivants, indices 0..N-1
    std::vector<team> teams;    // equipes encore possibles
    bool running = true;
    bool death_pending = false; // condition "la partie continue" a appliquer

    static bool in(std::uint32_t m, int i) { return (m >> i) & 1u; }

    void generate(int start, int left, std::uint32_t m) {
      if (left == 0) { teams.push_back({m, 0.0}); return; }
      for (int i = start; i <= N - left; ++i) generate(i + 1, left - 1, m | (1u << i));
    }

    int wolves_alive(std::uint32_t m) const {
      int c = 0;
      for (int i : V) c += in(m, i);
      return c;
    }

    // Si l'equipe m etait celle des loups, quelle chance avait i de voter contre j ?
    double proba_vote(std::uint32_t m, int i, int j) const {
      double poids_de_j = 0, total = 0;
      for (int k : V) {                 // toutes les cibles possibles de i
        if (k == i) continue;
        bool complices = in(m, i) && in(m, k);
        double poids = complices ? W(i, k) : 1.0;
        total += poids;
        if (k == j) poids_de_j = poids;
      }
      return poids_de_j / total;
    }

    // Meme question pour n'importe quel evenement. 0 signifie "impossible".
    double proba_evenement(std::uint32_t m, char type, int i, int j) const {
      bool loup = in(m, i);
      switch (type) {
        case 'v': return proba_vote(m, i, j);
        case 'n': return loup ? 0.0 : 1.0 / (V.size() - wolves_alive(m));  // tue la nuit
        case 'l': return loup ? 1.0 : 0.0;  // revele loup
        case 'g': return loup ? 0.0 : 1.0;  // revele villageois
        default:  return 1.0;               // 'c' : role cache, on n'apprend rien
      }
    }

    // Avec l'equipe m, la partie pourrait-elle encore continuer ?
    bool partie_continue(std::uint32_t m) const {
      int loups = wolves_alive(m);
      int villageois = static_cast<int>(V.size()) - loups;
      return loups > 0 && loups < villageois;
    }

    void check_alive(int i) const {
      if (!V.count(i)) throw std::runtime_error("joueur inconnu ou mort");
    }

    // Met a jour toutes les equipes apres un evenement
    void apply(char type, int i, int j) {
      check_alive(i);
      if (type == 'v') {
        check_alive(j);
        if (i == j) throw std::runtime_error("vote contre soi-meme interdit");
      }

      // Un vote ou une nuit apres une mort prouve que la partie n'etait pas finie
      bool verifier_fin = death_pending && (type == 'v' || type == 'n');

      std::vector<team> restantes;
      for (const team& t : teams) {
        if (verifier_fin && !partie_continue(t.mask)) continue;
        double proba = proba_evenement(t.mask, type, i, j);
        if (proba == 0.0) continue;  // equipe eliminee
        restantes.push_back({t.mask, t.logl + std::log(proba)});
      }
      if (restantes.empty()) throw std::runtime_error("evenement impossible : ignore");
      teams = restantes;

      if (type == 'v') {
        death_pending = false;
      } else {             // tous les autres evenements sont des morts
        V.erase(i);
        death_pending = true;
        if (type == 'n') ++r;
      }
    }

  public:
    using ranking = std::vector<std::pair<double, std::uint32_t>>;  // {proba, equipe}

    int players() const { return N; }
    int wolves() const { return K; }
    double weight(int i, int k) const { return W(i, k); }
    void observe(char type, int i, int j = 0) { apply(type, i, j); }  // indices 0..N-1

    // les n equipes les plus probables
    ranking top(size_t n) const {
      double best = -std::numeric_limits<double>::infinity();
      for (const team& t : teams) best = std::max(best, t.logl);
      ranking post;
      double Z = 0;
      for (const team& t : teams) {
        double p = std::exp(t.logl - best);
        post.push_back({p, t.mask});
        Z += p;
      }
      for (auto& e : post) e.first /= Z;
      std::sort(post.rbegin(), post.rend());
      if (post.size() > n) post.resize(n);
      return post;
    }

    game_config(const std::vector<float>& data, const std::vector<int>& shape, int wolves)
        : W(data, shape), N(W.n()), K(wolves) {
      if (K < 1 || 2 * K >= N) throw std::invalid_argument("il faut 1 <= K < N/2");
      for (int i = 0; i < N; ++i) V.insert(i);
      generate(0, K, 0u);
    }

    bool is_valid() const { return running; }

    // Lit et applique un evenement (joueurs numerotes de 1 a N)
    void play() {
      std::printf("tour %d > ", r);
      std::fflush(stdout);
      std::string line;
      if (!std::getline(std::cin, line)) { running = false; return; }
      std::istringstream in_(line);
      char type;
      int i = 0, j = 0;
      if (!(in_ >> type)) return;
      if (type == 'q') { running = false; return; }
      if (type == 'p') { display(); return; }
      if (std::string("vnlgc").find(type) == std::string::npos || !(in_ >> i) ||
          (type == 'v' && !(in_ >> j))) {
        std::puts("commandes : v i j | n i | l i | g i | c i | p | q");
        return;
      }
      try { apply(type, i - 1, j - 1); }
      catch (const std::runtime_error& e) { std::puts(e.what()); }
    }

    void display() const {
      double best = -std::numeric_limits<double>::infinity();
      for (const team& t : teams) best = std::max(best, t.logl);

      std::vector<std::pair<double, std::uint32_t>> post;
      double Z = 0;
      for (const team& t : teams) {
        double p = std::exp(t.logl - best);  // log-sum-exp
        post.push_back({p, t.mask});
        Z += p;
      }
      std::sort(post.rbegin(), post.rend());

      std::puts("\njoueur  P(loup)");
      for (int i = 0; i < N; ++i) {
        double p = 0;
        for (const auto& e : post)
          if (in(e.second, i)) p += e.first;
        std::printf("%6d  %6.2f %%%s\n", i + 1, 100 * p / Z, V.count(i) ? "" : "  (mort)");
      }
      std::puts("equipes les plus probables :");
      for (size_t e = 0; e < post.size() && e < 5; ++e) {
        std::printf("  {");
        for (int i = 0; i < N; ++i)
          if (in(post[e].second, i)) std::printf(" %d", i + 1);
        std::printf(" }  %.2f %%\n", 100 * post[e].first / Z);
      }
    }
};

class simulator {
  public:
    // mesures apres le vote d'un tour donne
    struct mesure {
      int parties = 0;  // nombre de parties encore en cours a ce tour
      double top1 = 0, top3 = 0, loups_trouves = 0;
    };

    // true_lambda : comportement reel des loups simules (< 0 : celui de la config)
    simulator(const game_config& cfg, int nb_simulation, double true_lambda = -1,
              unsigned seed = 42)
        : initial(cfg), nb(nb_simulation), lambda(true_lambda), rng(seed) {
      if (nb < 1) throw std::invalid_argument("nb_simulation >= 1");
    }

    // resultat[t] = mesures apres le vote du tour t+1
    std::vector<mesure> run() {
      std::vector<mesure> tours;
      for (int s = 0; s < nb; ++s) play_one(tours);
      for (mesure& x : tours) {
        x.top1 /= x.parties;
        x.top3 /= x.parties;
        x.loups_trouves /= static_cast<double>(x.parties) * initial.wolves();
      }
      return tours;
    }

  private:
    game_config initial;
    int nb;
    double lambda;
    std::mt19937 rng;

    // compare les propositions du modele a la vraie equipe
    void mesurer(mesure& x, const game_config& model, std::uint32_t truth) const {
      game_config::ranking best = model.top(3);
      x.parties += 1;
      for (size_t k = 0; k < best.size(); ++k)
        if (best[k].second == truth) {
          x.top3 += 1;
          if (k == 0) x.top1 += 1;
        }
      for (int i = 0; i < initial.players(); ++i)
        x.loups_trouves += ((truth & best[0].second) >> i) & 1u;
    }

    // joue une partie complete
    void play_one(std::vector<mesure>& tours) {
      const int N = initial.players();
      game_config model = initial;  // copie neuve, qui ignore la verite
      std::vector<int> alive(N);
      for (int i = 0; i < N; ++i) alive[i] = i;
      std::vector<int> order = alive;
      std::shuffle(order.begin(), order.end(), rng);
      std::uint32_t truth = 0;
      for (int k = 0; k < initial.wolves(); ++k) truth |= 1u << order[k];
      auto wolf = [&](int i) { return (truth >> i) & 1u; };
      auto over = [&] {
        int w = 0;
        for (int i : alive) w += wolf(i);
        return w == 0 || 2 * w >= static_cast<int>(alive.size());
      };
      // roles caches ('c') : sinon les loups elimines donneraient la reponse
      auto kill = [&](char type, int v) {
        model.observe(type, v);
        alive.erase(std::find(alive.begin(), alive.end(), v));
      };

      for (size_t tour = 0; !over(); ++tour) {
        // 1. chaque vivant vote
        std::vector<int> count(N, 0);
        for (int i : alive) {
          std::vector<double> w;
          for (int k : alive) {
            double x = 1.0;
            if (k == i) x = 0.0;
            else if (wolf(i) && wolf(k)) x = lambda < 0 ? initial.weight(i, k) : lambda;
            w.push_back(x);
          }
          int j = alive[std::discrete_distribution<int>(w.begin(), w.end())(rng)];
          model.observe('v', i, j);
          ++count[j];
        }
        // 2. on mesure le modele
        if (tour == tours.size()) tours.push_back({});
        mesurer(tours[tour], model, truth);

        // 3. le village elimine le plus vote (egalite tiree au sort)
        int most = *std::max_element(count.begin(), count.end());
        std::vector<int> tied;
        for (int i : alive)
          if (count[i] == most) tied.push_back(i);
        kill('c', tied[std::uniform_int_distribution<size_t>(0, tied.size() - 1)(rng)]);
        if (over()) break;

        // 4. la nuit, les loups tuent un villageois
        std::vector<int> villagers;
        for (int i : alive)
          if (!wolf(i)) villagers.push_back(i);
        kill('n', villagers[std::uniform_int_distribution<size_t>(0, villagers.size() - 1)(rng)]);
      }
    }
};

}  // namespace config
