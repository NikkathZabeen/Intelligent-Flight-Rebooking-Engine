#include "Reaccommodation.hpp"

#ifdef USE_ORTOOLS
#include "ortools/linear_solver/linear_solver.h"
#endif

namespace airline {

namespace {

Assignment makeAssignment(
    int passenger_index,
    int seat_index,
    const SeatNode& seat,
    double score,
    const std::vector<Passenger>& passengers,
    const std::vector<Flight>& flights) {
    const Passenger& passenger = passengers[passenger_index];
    const Flight& flight = flights[seat.flight_index];
    Assignment assignment;
    assignment.passenger_index = passenger_index;
    assignment.flight_index = seat.flight_index;
    assignment.seat_index = seat_index;
    assignment.assigned_cabin = seat.cabin;
    assignment.score = score;
    assignment.delay_minutes = std::max(0, flight.arrival_time - passenger.original_arrival_time);
    assignment.cabin_downgrade = cabinRank(seat.cabin) < cabinRank(passenger.cabin);
    return assignment;
}

} // namespace

OptimizationResult Optimizer::solveWithHungarian(
    const std::vector<Passenger>& passengers,
    const std::vector<Flight>& flights,
    const BipartiteGraph& graph) {
    const int n = static_cast<int>(passengers.size());
    const int seat_count = static_cast<int>(graph.seats.size());
    const int dummy_count = n;

    std::vector<std::vector<double>> weights(
        n,
        std::vector<double>(seat_count + dummy_count, NEG_INF));

    for (int i = 0; i < n; ++i) {
        for (int d = 0; d < dummy_count; ++d) {
            weights[i][seat_count + d] = 0.0;
        }
        for (const auto& edge : graph.adjacency[i]) {
            weights[i][edge.seat_index] = std::max(weights[i][edge.seat_index], edge.weight);
        }
    }

    const std::vector<int> seat_assignment = Hungarian::maximize(weights);
    OptimizationResult result;
    result.solver_name = "Hungarian";

    for (int p = 0; p < static_cast<int>(seat_assignment.size()); ++p) {
        const int assigned_column = seat_assignment[p];
        if (assigned_column >= 0 && assigned_column < seat_count && weights[p][assigned_column] > 0.0) {
            result.assignments.push_back(makeAssignment(
                p,
                assigned_column,
                graph.seats[assigned_column],
                weights[p][assigned_column],
                passengers,
                flights));
            result.objective_value += weights[p][assigned_column];
        }
    }

    return result;
}

OptimizationResult Optimizer::solveWithMinCostMaxFlow(
    const std::vector<Passenger>& passengers,
    const std::vector<Flight>& flights,
    const BipartiteGraph& graph) {
    const int passenger_count = static_cast<int>(passengers.size());
    const int seat_count = static_cast<int>(graph.seats.size());

    const int source = 0;
    const int passenger_start = 1;
    const int seat_start = passenger_start + passenger_count;
    const int sink = seat_start + seat_count;
    MinCostMaxFlow flow_solver(sink + 1);

    for (int p = 0; p < passenger_count; ++p) {
        flow_solver.addEdge(source, passenger_start + p, 1, 0.0);
        flow_solver.addEdge(passenger_start + p, sink, 1, 0.0); // unassigned option.
        for (const auto& edge : graph.adjacency[p]) {
            flow_solver.addEdge(passenger_start + p, seat_start + edge.seat_index, 1, -edge.weight);
        }
    }

    for (int s = 0; s < seat_count; ++s) {
        flow_solver.addEdge(seat_start + s, sink, 1, 0.0);
    }

    const auto [sent_flow, min_cost] = flow_solver.minCostMaxFlow(source, sink, passenger_count);

    OptimizationResult result;
    result.solver_name = "Min-Cost Max-Flow";
    result.objective_value = -min_cost;
    if (sent_flow < passenger_count) {
        result.message = "Only " + std::to_string(sent_flow) + " passenger flow units were routed.";
    }

    const auto& residual = flow_solver.graph();
    for (int p = 0; p < passenger_count; ++p) {
        const int node = passenger_start + p;
        for (const auto& edge : residual[node]) {
            if (edge.to >= seat_start && edge.to < seat_start + seat_count &&
                edge.capacity == 0 && edge.cost < 0.0) {
                const int seat_index = edge.to - seat_start;
                result.assignments.push_back(makeAssignment(
                    p,
                    seat_index,
                    graph.seats[seat_index],
                    -edge.cost,
                    passengers,
                    flights));
            }
        }
    }

    std::sort(result.assignments.begin(), result.assignments.end(), [](const Assignment& lhs, const Assignment& rhs) {
        return lhs.passenger_index < rhs.passenger_index;
    });

    return result;
}

OptimizationResult Optimizer::solveWithORTools(
    const std::vector<Passenger>& passengers,
    const std::vector<Flight>& flights,
    const CompatibilityMatrix& matrix,
    const BusinessRules&) {
#ifdef USE_ORTOOLS
    using operations_research::MPSolver;
    using operations_research::MPVariable;
    using operations_research::MPConstraint;

    std::unique_ptr<MPSolver> solver(MPSolver::CreateSolver("CBC_MIXED_INTEGER_PROGRAMMING"));
    if (!solver) {
        return {"OR-Tools", {}, 0.0, false, "OR-Tools CBC solver is not available in this build."};
    }

    const int n = static_cast<int>(passengers.size());
    const int m = static_cast<int>(flights.size());
    std::vector<std::vector<MPVariable*>> x(n, std::vector<MPVariable*>(m, nullptr));

    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < m; ++j) {
            const double upper_bound = matrix[i][j].feasible ? 1.0 : 0.0;
            x[i][j] = solver->MakeBoolVar("x_" + std::to_string(i) + "_" + std::to_string(j));
            x[i][j]->SetBounds(0.0, upper_bound);
        }
    }

    for (int i = 0; i < n; ++i) {
        MPConstraint* one_flight = solver->MakeRowConstraint(0.0, 1.0);
        for (int j = 0; j < m; ++j) {
            one_flight->SetCoefficient(x[i][j], 1.0);
        }
    }

    for (int j = 0; j < m; ++j) {
        MPConstraint* capacity = solver->MakeRowConstraint(0.0, flights[j].available_seats);
        for (int i = 0; i < n; ++i) {
            capacity->SetCoefficient(x[i][j], 1.0);
        }
    }

    auto* objective = solver->MutableObjective();
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < m; ++j) {
            objective->SetCoefficient(x[i][j], matrix[i][j].feasible ? matrix[i][j].score : 0.0);
        }
    }
    objective->SetMaximization();

    const MPSolver::ResultStatus status = solver->Solve();
    if (status != MPSolver::OPTIMAL && status != MPSolver::FEASIBLE) {
        return {"OR-Tools", {}, 0.0, true, "No feasible OR-Tools assignment found."};
    }

    OptimizationResult result;
    result.solver_name = "OR-Tools MIP";
    result.objective_value = objective->Value();

    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < m; ++j) {
            if (x[i][j]->solution_value() > 0.5) {
                Assignment assignment;
                assignment.passenger_index = i;
                assignment.flight_index = j;
                assignment.seat_index = -1;
                assignment.assigned_cabin = matrix[i][j].best_cabin;
                assignment.score = matrix[i][j].score;
                assignment.delay_minutes = std::max(0, flights[j].arrival_time - passengers[i].original_arrival_time);
                assignment.cabin_downgrade = cabinRank(assignment.assigned_cabin) < cabinRank(passengers[i].cabin);
                result.assignments.push_back(assignment);
            }
        }
    }
    return result;
#else
    (void)passengers;
    (void)flights;
    (void)matrix;
    return {
        "OR-Tools MIP",
        {},
        0.0,
        false,
        "Optional OR-Tools code is present but this binary was compiled without -DUSE_ORTOOLS and OR-Tools libraries."
    };
#endif
}

} // namespace airline
