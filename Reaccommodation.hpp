#pragma once

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <limits>
#include <memory>
#include <map>
#include <numeric>
#include <optional>
#include <queue>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace airline {

constexpr double NEG_INF = -1.0e15;

enum class Cabin { Y = 1, J = 2, F = 3 };

std::string cabinToString(Cabin cabin);
Cabin cabinFromString(const std::string& value);
int cabinRank(Cabin cabin);

struct Passenger {
    std::string pnr_id;
    Cabin cabin = Cabin::Y;
    std::string booking_class;
    std::string loyalty_level;
    std::vector<std::string> ssr_codes;
    std::vector<std::string> paid_services;
    std::string booking_type;
    int number_of_passengers = 1;
    int number_of_connections = 0;
    int original_arrival_time = 0; // minutes from day start, can exceed 1440 for next day.
};

struct Flight {
    std::string flight_id;
    int departure_time = 0;
    int arrival_time = 0;
    int available_seats = 0;
    std::map<Cabin, int> cabin_availability;
    int number_of_stops = 0;
    std::unordered_set<std::string> ancillary_support;
    std::unordered_set<std::string> ssr_support;
    std::unordered_set<std::string> accepted_booking_classes;
};

struct BusinessRules {
    std::unordered_map<std::string, int> ssr_score;
    std::unordered_map<std::string, int> booking_class_score;
    std::unordered_map<std::string, int> loyalty_score;
    std::unordered_map<std::string, int> paid_service_score;
    std::unordered_map<std::string, int> booking_type_score;
    std::unordered_set<std::string> hard_ssr_codes;
    bool allow_downgrades = true;
    int max_downgrade_steps = 1;
    int max_connection_increase = 1;
    int max_arrival_delay_minutes = 24 * 60;
    bool strict_booking_class_match = false;
};

struct PassengerRank {
    int passenger_index = -1;
    double score = 0.0;
};

struct FlightRank {
    int flight_index = -1;
    double score = 0.0;
};

struct CompatibilityCell {
    double score = NEG_INF;
    Cabin best_cabin = Cabin::Y;
    bool feasible = false;
    std::string reason;
};

using CompatibilityMatrix = std::vector<std::vector<CompatibilityCell>>;

struct SeatNode {
    std::string seat_id;
    int flight_index = -1;
    Cabin cabin = Cabin::Y;
};

struct GraphEdge {
    int passenger_index = -1;
    int seat_index = -1;
    double weight = 0.0;
};

struct BipartiteGraph {
    std::vector<SeatNode> seats;
    std::vector<std::vector<GraphEdge>> adjacency;
};

struct Assignment {
    int passenger_index = -1;
    int flight_index = -1;
    int seat_index = -1;
    Cabin assigned_cabin = Cabin::Y;
    double score = 0.0;
    int delay_minutes = 0;
    bool cabin_downgrade = false;
};

struct OptimizationResult {
    std::string solver_name;
    std::vector<Assignment> assignments;
    double objective_value = 0.0;
    bool available = true;
    std::string message;
};

struct Scenario {
    std::vector<Passenger> passengers;
    std::vector<Flight> flights;
    BusinessRules rules;
};

class PassengerRanking {
public:
    static double scorePassenger(const Passenger& passenger, const BusinessRules& rules);
    static std::vector<PassengerRank> rankPassengers(
        const std::vector<Passenger>& passengers,
        const BusinessRules& rules);
};

class FlightRanking {
public:
    static double scoreFlight(const Flight& flight, int target_arrival_time);
    static std::vector<FlightRank> rankFlights(
        const std::vector<Flight>& flights,
        int target_arrival_time);
};

class CompatibilityMatrixBuilder {
public:
    static CompatibilityMatrix build(
        const std::vector<Passenger>& passengers,
        const std::vector<Flight>& flights,
        const BusinessRules& rules);

    static CompatibilityCell scorePassengerFlight(
        const Passenger& passenger,
        const Flight& flight,
        const BusinessRules& rules);

    static double scorePassengerFlightSeat(
        const Passenger& passenger,
        const Flight& flight,
        Cabin assigned_cabin,
        const BusinessRules& rules);

    static bool cabinAssignmentAllowed(
        Cabin requested,
        Cabin assigned,
        const BusinessRules& rules);
};

class GraphBuilder {
public:
    static BipartiteGraph buildSeatExpandedGraph(
        const std::vector<Passenger>& passengers,
        const std::vector<Flight>& flights,
        const CompatibilityMatrix& matrix,
        const BusinessRules& rules);
};

class Hungarian {
public:
    static std::vector<int> maximize(const std::vector<std::vector<double>>& weights);
};

class MinCostMaxFlow {
public:
    struct Edge {
        int to;
        int rev;
        int capacity;
        double cost;
    };

    explicit MinCostMaxFlow(int node_count);
    void addEdge(int from, int to, int capacity, double cost);
    std::pair<int, double> minCostMaxFlow(int source, int sink, int requested_flow);
    const std::vector<std::vector<Edge>>& graph() const;

private:
    std::vector<std::vector<Edge>> graph_;
};

class Optimizer {
public:
    static OptimizationResult solveWithHungarian(
        const std::vector<Passenger>& passengers,
        const std::vector<Flight>& flights,
        const BipartiteGraph& graph);

    static OptimizationResult solveWithMinCostMaxFlow(
        const std::vector<Passenger>& passengers,
        const std::vector<Flight>& flights,
        const BipartiteGraph& graph);

    static OptimizationResult solveWithORTools(
        const std::vector<Passenger>& passengers,
        const std::vector<Flight>& flights,
        const CompatibilityMatrix& matrix,
        const BusinessRules& rules);
};

class ReportGenerator {
public:
    static void printRankingReport(
        const std::vector<Passenger>& passengers,
        const std::vector<PassengerRank>& passenger_ranks,
        const std::vector<Flight>& flights,
        const std::vector<FlightRank>& flight_ranks,
        std::ostream& out,
        int limit = 10);

    static void printOptimizationReport(
        const std::vector<Passenger>& passengers,
        const std::vector<Flight>& flights,
        const OptimizationResult& result,
        std::ostream& out);

    static void printComplexityAnalysis(std::ostream& out);
};

Scenario generateSyntheticScenario(int passenger_count, int flight_count, unsigned seed);
std::string formatClock(int minutes);

} // namespace airline
