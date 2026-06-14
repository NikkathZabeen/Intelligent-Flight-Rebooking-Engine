#include "Reaccommodation.hpp"

namespace airline {

std::vector<int> Hungarian::maximize(const std::vector<std::vector<double>>& weights) {
    const int n = static_cast<int>(weights.size());
    if (n == 0) return {};

    int m = 0;
    for (const auto& row : weights) {
        m = std::max(m, static_cast<int>(row.size()));
    }
    if (m < n) m = n;

    double max_weight = 0.0;
    for (const auto& row : weights) {
        for (double value : row) {
            if (value > NEG_INF / 2) {
                max_weight = std::max(max_weight, value);
            }
        }
    }

    const double blocked_cost = 1.0e12;
    std::vector<std::vector<double>> cost(n + 1, std::vector<double>(m + 1, max_weight));
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < static_cast<int>(weights[i].size()); ++j) {
            if (weights[i][j] <= NEG_INF / 2) {
                cost[i + 1][j + 1] = blocked_cost;
            } else {
                cost[i + 1][j + 1] = max_weight - weights[i][j];
            }
        }
    }

    std::vector<double> u(n + 1), v(m + 1);
    std::vector<int> p(m + 1), way(m + 1);

    for (int i = 1; i <= n; ++i) {
        p[0] = i;
        int j0 = 0;
        std::vector<double> minv(m + 1, std::numeric_limits<double>::infinity());
        std::vector<char> used(m + 1, false);

        do {
            used[j0] = true;
            const int i0 = p[j0];
            double delta = std::numeric_limits<double>::infinity();
            int j1 = 0;

            for (int j = 1; j <= m; ++j) {
                if (used[j]) continue;
                const double cur = cost[i0][j] - u[i0] - v[j];
                if (cur < minv[j]) {
                    minv[j] = cur;
                    way[j] = j0;
                }
                if (minv[j] < delta) {
                    delta = minv[j];
                    j1 = j;
                }
            }

            for (int j = 0; j <= m; ++j) {
                if (used[j]) {
                    u[p[j]] += delta;
                    v[j] -= delta;
                } else {
                    minv[j] -= delta;
                }
            }
            j0 = j1;
        } while (p[j0] != 0);

        do {
            const int j1 = way[j0];
            p[j0] = p[j1];
            j0 = j1;
        } while (j0 != 0);
    }

    std::vector<int> assignment(n, -1);
    for (int j = 1; j <= m; ++j) {
        if (p[j] > 0 && p[j] <= n) {
            const int row = p[j] - 1;
            assignment[row] = j - 1;
            if (assignment[row] >= static_cast<int>(weights[row].size()) ||
                weights[row][assignment[row]] <= NEG_INF / 2) {
                assignment[row] = -1;
            }
        }
    }

    return assignment;
}

} // namespace airline
