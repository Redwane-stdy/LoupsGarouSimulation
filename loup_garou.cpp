#include <cstdio>
#include "loup_garou.hpp"

int main() {
  const int N = 15, K = 5, nb_simulation = 5000;
  config::game_config game(std::vector<float>(N * N, 0.3f), {N, N}, K);

  std::printf("hasard : top1 0.03 %%, top3 0.1 %%, loups trouves 33.3 %%\n");
  for (double true_lambda : {0.3, 1.0}) {
    std::printf("\nlambda reel %.1f\n", true_lambda);
    auto tours = config::simulator(game, nb_simulation, true_lambda).run();
    for (size_t t = 0; t < tours.size(); ++t)
      std::printf("tour %zu (%4d parties) : top1 %5.1f %%, top3 %5.1f %%, loups trouves %.1f %%\n",
                  t + 1, tours[t].parties, 100 * tours[t].top1, 100 * tours[t].top3,
                  100 * tours[t].loups_trouves);
  }
}
