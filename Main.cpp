#include "Reaccommodation.hpp"

namespace airline {

namespace {

BusinessRules defaultRules() {
    BusinessRules rules;
    rules.ssr_score = {
        {"MEDA", 160}, {"WCHC", 140}, {"WCHR", 100}, {"WCHS", 110},
        {"BLND", 90}, {"DEAF", 80}, {"INFT", 70}, {"UMNR", 120}, {"VGML", 15}
    };
    rules.booking_class_score = {
        {"F", 180}, {"A", 150}, {"J", 145}, {"C", 130}, {"D", 115},
        {"Y", 90}, {"B", 80}, {"M", 70}, {"H", 55}, {"Q", 40}, {"V", 30}, {"T", 20}
    };
    rules.loyalty_score = {
        {"INVITE", 280}, {"PLATINUM", 220}, {"GOLD", 150}, {"SILVER", 80}, {"NONE", 0}
    };
    rules.paid_service_score = {
        {"EXTRA_BAG", 35}, {"PREFERRED_SEAT", 40}, {"LOUNGE", 50}, {"WIFI", 18}, {"MEAL", 12}
    };
    rules.booking_type_score = {
        {"CORPORATE", 120}, {"GROUP", 70}, {"LEISURE", 20}, {"AWARD", 10}, {"STAFF", -20}
    };
    rules.hard_ssr_codes = {"MEDA", "WCHC", "WCHR", "WCHS", "BLND", "DEAF", "UMNR"};
    rules.allow_downgrades = true;
    rules.max_downgrade_steps = 1;
    rules.max_connection_increase = 1;
    rules.max_arrival_delay_minutes = 20 * 60;
    return rules;
}

template <typename T>
T weightedChoice(
    std::mt19937& rng,
    const std::vector<std::pair<T, int>>& weighted_values) {
    int total = 0;
    for (const auto& [_, weight] : weighted_values) total += weight;
    std::uniform_int_distribution<int> pick(1, total);
    int remaining = pick(rng);
    for (const auto& item : weighted_values) {
        remaining -= item.second;
        if (remaining <= 0) return item.first;
    }
    return weighted_values.back().first;
}

std::vector<std::string> sampleSubset(
    std::mt19937& rng,
    const std::vector<std::string>& values,
    double probability_per_item,
    int max_items) {
    std::vector<std::string> selected;
    std::bernoulli_distribution include(probability_per_item);
    for (const auto& value : values) {
        if (include(rng)) selected.push_back(value);
        if (static_cast<int>(selected.size()) >= max_items) break;
    }
    return selected;
}

std::unordered_set<std::string> setFromVector(const std::vector<std::string>& values) {
    return std::unordered_set<std::string>(values.begin(), values.end());
}

std::string pnrId(int i) {
    std::ostringstream out;
    out << "PNR" << std::setfill('0') << std::setw(6) << i;
    return out.str();
}

std::string flightId(int i) {
    std::ostringstream out;
    out << "ALT" << std::setfill('0') << std::setw(4) << i;
    return out.str();
}

} // namespace

Scenario generateSyntheticScenario(int passenger_count, int flight_count, unsigned seed) {
    std::mt19937 rng(seed);
    Scenario scenario;
    scenario.rules = defaultRules();
    scenario.passengers.reserve(passenger_count);
    scenario.flights.reserve(flight_count);

    const int disrupted_arrival = 12 * 60;
    const std::vector<std::string> hard_ssrs = {"MEDA", "WCHC", "WCHR", "WCHS", "BLND", "DEAF", "UMNR"};
    const std::vector<std::string> soft_ssrs = {"INFT", "VGML"};
    const std::vector<std::string> services = {"EXTRA_BAG", "PREFERRED_SEAT", "LOUNGE", "WIFI", "MEAL"};

    const std::vector<std::pair<Cabin, int>> cabin_weights = {
        {Cabin::Y, 84}, {Cabin::J, 13}, {Cabin::F, 3}
    };
    const std::vector<std::pair<std::string, int>> loyalty_weights = {
        {"NONE", 52}, {"SILVER", 20}, {"GOLD", 17}, {"PLATINUM", 9}, {"INVITE", 2}
    };
    const std::vector<std::pair<std::string, int>> booking_type_weights = {
        {"LEISURE", 52}, {"CORPORATE", 24}, {"GROUP", 10}, {"AWARD", 10}, {"STAFF", 4}
    };
    const std::vector<std::pair<int, int>> connection_weights = {
        {0, 64}, {1, 27}, {2, 8}, {3, 1}
    };
    const std::vector<std::pair<int, int>> pax_count_weights = {
        {1, 72}, {2, 17}, {3, 5}, {4, 4}, {5, 2}
    };

    for (int i = 0; i < passenger_count; ++i) {
        Passenger p;
        p.pnr_id = pnrId(i + 1);
        p.cabin = weightedChoice(rng, cabin_weights);

        if (p.cabin == Cabin::F) {
            p.booking_class = weightedChoice<std::string>(rng, {{"F", 65}, {"A", 35}});
        } else if (p.cabin == Cabin::J) {
            p.booking_class = weightedChoice<std::string>(rng, {{"J", 40}, {"C", 32}, {"D", 28}});
        } else {
            p.booking_class = weightedChoice<std::string>(rng, {
                {"Y", 12}, {"B", 15}, {"M", 18}, {"H", 18}, {"Q", 16}, {"V", 12}, {"T", 9}
            });
        }

        p.loyalty_level = weightedChoice(rng, loyalty_weights);
        p.booking_type = weightedChoice(rng, booking_type_weights);
        p.number_of_passengers = weightedChoice(rng, pax_count_weights);
        p.number_of_connections = weightedChoice(rng, connection_weights);
        p.original_arrival_time = disrupted_arrival + std::uniform_int_distribution<int>(-20, 45)(rng);

        std::bernoulli_distribution rare_hard_ssr(0.035);
        for (const auto& ssr : hard_ssrs) {
            if (rare_hard_ssr(rng)) p.ssr_codes.push_back(ssr);
        }
        auto soft = sampleSubset(rng, soft_ssrs, 0.05, 1);
        p.ssr_codes.insert(p.ssr_codes.end(), soft.begin(), soft.end());
        p.paid_services = sampleSubset(rng, services, 0.18, 3);

        scenario.passengers.push_back(std::move(p));
    }

    std::uniform_int_distribution<int> depart_offset(25, 22 * 60);
    std::uniform_int_distribution<int> duration(80, 260);
    std::vector<std::string> all_classes = {"F", "A", "J", "C", "D", "Y", "B", "M", "H", "Q", "V", "T"};

    for (int i = 0; i < flight_count; ++i) {
        Flight f;
        f.flight_id = flightId(i + 1);
        f.number_of_stops = weightedChoice<int>(rng, {{0, 68}, {1, 25}, {2, 7}});
        f.departure_time = 9 * 60 + depart_offset(rng);
        f.arrival_time = f.departure_time + duration(rng) + f.number_of_stops * 90;

        const int target_average_seats = std::max(8, passenger_count / std::max(1, flight_count) + 8);
        const int seat_low = std::max(4, target_average_seats / 2);
        const int seat_high = std::max(seat_low + 1, target_average_seats + 12);
        f.available_seats = std::uniform_int_distribution<int>(seat_low, seat_high)(rng);

        const int f_seats = std::bernoulli_distribution(0.35)(rng) ? std::min(4, f.available_seats / 20 + 1) : 0;
        const int j_seats = std::bernoulli_distribution(0.75)(rng) ? std::min(12, f.available_seats / 6 + 2) : 0;
        const int y_seats = std::max(0, f.available_seats - f_seats - j_seats);
        f.cabin_availability[Cabin::F] = f_seats;
        f.cabin_availability[Cabin::J] = j_seats;
        f.cabin_availability[Cabin::Y] = y_seats;

        f.ancillary_support = setFromVector(sampleSubset(rng, services, 0.72, 5));
        f.ssr_support = setFromVector(sampleSubset(rng, hard_ssrs, 0.78, 7));
        for (const auto& ssr : soft_ssrs) f.ssr_support.insert(ssr);

        f.accepted_booking_classes = setFromVector(sampleSubset(rng, all_classes, 0.75, 12));
        if (f.accepted_booking_classes.empty()) {
            f.accepted_booking_classes.insert("*");
        }

        scenario.flights.push_back(std::move(f));
    }

    return scenario;
}

} // namespace airline

int main(int argc, char** argv) {
    using namespace airline;

    std::string size = argc >= 2 ? argv[1] : "small";
    std::string solver = argc >= 3 ? argv[2] : "both";
    unsigned seed = argc >= 4 ? static_cast<unsigned>(std::stoul(argv[3])) : 42U;

    int passenger_count = 100;
    int flight_count = 10;
    if (size == "medium") {
        passenger_count = 1000;
        flight_count = 50;
    } else if (size == "large") {
        passenger_count = 10000;
        flight_count = 500;
    } else if (size != "small") {
        std::cerr << "Unknown size '" << size << "'. Use small, medium, or large.\n";
        return 2;
    }

    std::cout << "Generating " << size << " synthetic dataset: "
              << passenger_count << " passengers, " << flight_count << " flights, seed " << seed << "\n";

    Scenario scenario = generateSyntheticScenario(passenger_count, flight_count, seed);
    const int target_arrival = scenario.passengers.empty() ? 12 * 60 : scenario.passengers.front().original_arrival_time;

    const auto passenger_ranks = PassengerRanking::rankPassengers(scenario.passengers, scenario.rules);
    const auto flight_ranks = FlightRanking::rankFlights(scenario.flights, target_arrival);
    ReportGenerator::printRankingReport(
        scenario.passengers, passenger_ranks, scenario.flights, flight_ranks, std::cout, 10);

    std::cout << "\nBuilding compatibility matrix O(N*M)...\n";
    const auto matrix = CompatibilityMatrixBuilder::build(
        scenario.passengers, scenario.flights, scenario.rules);

    std::vector<OptimizationResult> results;
    const bool needs_graph = solver == "hungarian" || solver == "mcmf" || solver == "both" || solver == "all";

    if (needs_graph) {
        std::cout << "Building seat-expanded bipartite graph...\n";
        const auto graph = GraphBuilder::buildSeatExpandedGraph(
            scenario.passengers, scenario.flights, matrix, scenario.rules);
        std::cout << "Graph has " << graph.seats.size() << " seat nodes.\n";

        long long edge_count = 0;
        for (const auto& row : graph.adjacency) edge_count += row.size();
        std::cout << "Graph has " << edge_count << " feasible passenger-seat edges.\n";

        if (solver == "hungarian" || solver == "both" || solver == "all") {
            std::cout << "Running Hungarian optimizer...\n";
            results.push_back(Optimizer::solveWithHungarian(
                scenario.passengers, scenario.flights, graph));
        }
        if (solver == "mcmf" || solver == "both" || solver == "all") {
            std::cout << "Running Min-Cost Max-Flow optimizer...\n";
            results.push_back(Optimizer::solveWithMinCostMaxFlow(
                scenario.passengers, scenario.flights, graph));
        }
    }

    if (solver == "ortools" || solver == "all") {
        std::cout << "Running OR-Tools MIP optimizer...\n";
        results.push_back(Optimizer::solveWithORTools(
            scenario.passengers, scenario.flights, matrix, scenario.rules));
    }

    if (results.empty()) {
        std::cerr << "Unknown solver '" << solver << "'. Use hungarian, mcmf, both, ortools, or all.\n";
        return 2;
    }

    for (const auto& result : results) {
        ReportGenerator::printOptimizationReport(
            scenario.passengers, scenario.flights, result, std::cout);
    }

    if (results.size() >= 2) {
        std::cout << "\n=== Solver Comparison ===\n";
        for (const auto& result : results) {
            std::cout << std::left << std::setw(22) << result.solver_name
                      << " assigned=" << std::setw(6) << result.assignments.size()
                      << " objective=" << std::fixed << std::setprecision(2)
                      << result.objective_value
                      << (result.available ? "" : " (not available)")
                      << "\n";
        }
    }

    ReportGenerator::printComplexityAnalysis(std::cout);
    return 0;
}
