#include "Reaccommodation.hpp"

namespace airline {

std::string formatClock(int minutes) {
    const int day = minutes / (24 * 60);
    const int within_day = ((minutes % (24 * 60)) + 24 * 60) % (24 * 60);
    const int hh = within_day / 60;
    const int mm = within_day % 60;
    std::ostringstream out;
    if (day > 0) out << "D+" << day << " ";
    out << std::setfill('0') << std::setw(2) << hh << ":" << std::setw(2) << mm;
    return out.str();
}

void ReportGenerator::printRankingReport(
    const std::vector<Passenger>& passengers,
    const std::vector<PassengerRank>& passenger_ranks,
    const std::vector<Flight>& flights,
    const std::vector<FlightRank>& flight_ranks,
    std::ostream& out,
    int limit) {
    out << "\n=== Passenger Ranking: top " << std::min(limit, static_cast<int>(passenger_ranks.size())) << " ===\n";
    out << std::left << std::setw(14) << "PassengerID"
        << std::setw(8) << "Cabin"
        << std::setw(10) << "Class"
        << std::setw(14) << "Loyalty"
        << std::right << std::setw(10) << "Score" << "\n";

    for (int k = 0; k < std::min(limit, static_cast<int>(passenger_ranks.size())); ++k) {
        const auto& rank = passenger_ranks[k];
        const auto& p = passengers[rank.passenger_index];
        out << std::left << std::setw(14) << p.pnr_id
            << std::setw(8) << cabinToString(p.cabin)
            << std::setw(10) << p.booking_class
            << std::setw(14) << p.loyalty_level
            << std::right << std::setw(10) << std::fixed << std::setprecision(1) << rank.score << "\n";
    }

    out << "\n=== Flight Ranking: top " << std::min(limit, static_cast<int>(flight_ranks.size())) << " ===\n";
    out << std::left << std::setw(12) << "FlightID"
        << std::setw(12) << "Depart"
        << std::setw(12) << "Arrive"
        << std::right << std::setw(8) << "Seats"
        << std::setw(8) << "Stops"
        << std::setw(10) << "Score" << "\n";

    for (int k = 0; k < std::min(limit, static_cast<int>(flight_ranks.size())); ++k) {
        const auto& rank = flight_ranks[k];
        const auto& f = flights[rank.flight_index];
        out << std::left << std::setw(12) << f.flight_id
            << std::setw(12) << formatClock(f.departure_time)
            << std::setw(12) << formatClock(f.arrival_time)
            << std::right << std::setw(8) << f.available_seats
            << std::setw(8) << f.number_of_stops
            << std::setw(10) << std::fixed << std::setprecision(1) << rank.score << "\n";
    }
}

void ReportGenerator::printOptimizationReport(
    const std::vector<Passenger>& passengers,
    const std::vector<Flight>& flights,
    const OptimizationResult& result,
    std::ostream& out) {
    out << "\n=== " << result.solver_name << " Final Assignment Table ===\n";
    if (!result.available) {
        out << result.message << "\n";
        return;
    }
    if (!result.message.empty()) {
        out << result.message << "\n";
    }

    std::vector<int> assigned_by_passenger(passengers.size(), -1);
    for (int a = 0; a < static_cast<int>(result.assignments.size()); ++a) {
        assigned_by_passenger[result.assignments[a].passenger_index] = a;
    }

    const int display_limit = 100;
    out << std::left << std::setw(14) << "PassengerID"
        << std::setw(16) << "AssignedFlight"
        << std::setw(10) << "Cabin"
        << std::right << std::setw(16) << "AssignmentScore"
        << std::setw(12) << "DelayMin" << "\n";

    int displayed = 0;
    for (const auto& assignment : result.assignments) {
        if (displayed++ >= display_limit) break;
        out << std::left << std::setw(14) << passengers[assignment.passenger_index].pnr_id
            << std::setw(16) << flights[assignment.flight_index].flight_id
            << std::setw(10) << cabinToString(assignment.assigned_cabin)
            << std::right << std::setw(16) << std::fixed << std::setprecision(1) << assignment.score
            << std::setw(12) << assignment.delay_minutes << "\n";
    }
    if (static_cast<int>(result.assignments.size()) > display_limit) {
        out << "... " << (result.assignments.size() - display_limit)
            << " additional assignments omitted from console table.\n";
    }

    out << "\n=== Unassigned Passenger List ===\n";
    int unassigned_count = 0;
    int unassigned_displayed = 0;
    for (int i = 0; i < static_cast<int>(passengers.size()); ++i) {
        if (assigned_by_passenger[i] == -1) {
            ++unassigned_count;
            if (unassigned_displayed < display_limit) {
                out << passengers[i].pnr_id << "\n";
                ++unassigned_displayed;
            }
        }
    }
    if (unassigned_count > display_limit) {
        out << "... " << (unassigned_count - display_limit)
            << " additional unassigned passengers omitted from console list.\n";
    }
    if (unassigned_count == 0) {
        out << "None\n";
    }

    long long total_delay = 0;
    int cabin_downgrades = 0;
    for (const auto& assignment : result.assignments) {
        total_delay += assignment.delay_minutes;
        cabin_downgrades += assignment.cabin_downgrade ? 1 : 0;
    }
    const double average_delay = result.assignments.empty()
        ? 0.0
        : static_cast<double>(total_delay) / result.assignments.size();

    out << "\n=== Statistics ===\n";
    out << "Total passengers:      " << passengers.size() << "\n";
    out << "Assigned passengers:   " << result.assignments.size() << "\n";
    out << "Unassigned passengers: " << unassigned_count << "\n";
    out << "Average delay:         " << std::fixed << std::setprecision(2) << average_delay << " minutes\n";
    out << "Cabin downgrades:      " << cabin_downgrades << "\n";
    out << "Objective value:       " << std::fixed << std::setprecision(2) << result.objective_value << "\n";
}

void ReportGenerator::printComplexityAnalysis(std::ostream& out) {
    out << "\n=== Complexity and Scalability Analysis ===\n";
    out << "Passenger ranking: O(N log N) time, O(N) space after O(N) score computation.\n";
    out << "Flight ranking: O(M log M) time, O(M) space after O(M) score computation.\n";
    out << "Compatibility matrix: O(N*M) time and O(N*M) space.\n";
    out << "Seat-expanded graph: O(S + E) space, where S is total alternate seats and E is feasible passenger-seat edges.\n";
    out << "Hungarian: O(P^2*C) for P passengers and C columns after dummy columns; with C about S+P.\n";
    out << "Min-Cost Max-Flow: O(F*E*V) with SPFA in this implementation, where F is routed flow.\n";
    out << "OR-Tools MIP: worst-case exponential, but branch-and-cut can exploit sparse constraints and prove optimality bounds.\n\n";

    out << "Why Hungarian works: the seat-expanded problem is a linear assignment problem. Each passenger is matched to at most one column, each seat column is used at most once, and dummy columns represent unassigned passengers. Maximizing weights is converted to minimizing transformed costs without changing the optimal assignment.\n\n";

    out << "Why Min-Cost Max-Flow works: source-to-passenger arcs enforce one unit per passenger, passenger-to-seat arcs carry assignment utility as negative cost, and seat-to-sink arcs enforce capacity one. Sending each passenger either to a real seat or a zero-cost unassigned path minimizes total cost, which maximizes total compatibility score.\n\n";

    out << "Why OR-Tools may produce better global solutions: once additional business rules become linear constraints, the MIP model can optimize all of them together instead of relying on pre-expanded graph structure or pruning. It can also add fairness, group PNR constraints, protected downgrade limits, and disruption-specific policies while still searching globally.\n\n";

    out << "Scalability: ranking and matrix construction scale well to the requested large dataset. Exact seat-expanded matching can become memory-heavy when every passenger is compatible with many seats. Production systems normally add candidate pruning, sparse edge generation, per-cabin decomposition, rolling time windows, and solver time limits before attempting 10k by 500 optimization runs.\n";
}

} // namespace airline
