#include "Reaccommodation.hpp"

namespace airline {

MinCostMaxFlow::MinCostMaxFlow(int node_count) : graph_(node_count) {}

void MinCostMaxFlow::addEdge(int from, int to, int capacity, double cost) {
    Edge forward{to, static_cast<int>(graph_[to].size()), capacity, cost};
    Edge reverse{from, static_cast<int>(graph_[from].size()), 0, -cost};
    graph_[from].push_back(forward);
    graph_[to].push_back(reverse);
}

std::pair<int, double> MinCostMaxFlow::minCostMaxFlow(int source, int sink, int requested_flow) {
    const int n = static_cast<int>(graph_.size());
    int flow = 0;
    double cost = 0.0;

    while (flow < requested_flow) {
        std::vector<double> dist(n, std::numeric_limits<double>::infinity());
        std::vector<int> parent_node(n, -1);
        std::vector<int> parent_edge(n, -1);
        std::vector<char> in_queue(n, false);

        std::queue<int> q;
        dist[source] = 0.0;
        q.push(source);
        in_queue[source] = true;

        while (!q.empty()) {
            const int u = q.front();
            q.pop();
            in_queue[u] = false;

            for (int e = 0; e < static_cast<int>(graph_[u].size()); ++e) {
                const Edge& edge = graph_[u][e];
                if (edge.capacity <= 0) continue;
                if (dist[u] + edge.cost + 1e-9 < dist[edge.to]) {
                    dist[edge.to] = dist[u] + edge.cost;
                    parent_node[edge.to] = u;
                    parent_edge[edge.to] = e;
                    if (!in_queue[edge.to]) {
                        q.push(edge.to);
                        in_queue[edge.to] = true;
                    }
                }
            }
        }

        if (parent_node[sink] == -1) {
            break;
        }

        int augment = requested_flow - flow;
        for (int v = sink; v != source; v = parent_node[v]) {
            const Edge& edge = graph_[parent_node[v]][parent_edge[v]];
            augment = std::min(augment, edge.capacity);
        }

        for (int v = sink; v != source; v = parent_node[v]) {
            Edge& edge = graph_[parent_node[v]][parent_edge[v]];
            Edge& reverse = graph_[edge.to][edge.rev];
            edge.capacity -= augment;
            reverse.capacity += augment;
            cost += edge.cost * augment;
        }
        flow += augment;
    }

    return {flow, cost};
}

const std::vector<std::vector<MinCostMaxFlow::Edge>>& MinCostMaxFlow::graph() const {
    return graph_;
}

} // namespace airline
