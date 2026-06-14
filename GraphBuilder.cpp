#include "Reaccommodation.hpp"

namespace airline {

namespace {

int cabinAvailability(const Flight& flight, Cabin cabin) {
    auto it = flight.cabin_availability.find(cabin);
    return it == flight.cabin_availability.end() ? 0 : it->second;
}

} // namespace

BipartiteGraph GraphBuilder::buildSeatExpandedGraph(
    const std::vector<Passenger>& passengers,
    const std::vector<Flight>& flights,
    const CompatibilityMatrix& matrix,
    const BusinessRules& rules) {
    BipartiteGraph graph;
    graph.adjacency.assign(passengers.size(), {});

    std::vector<Cabin> cabin_order = {Cabin::F, Cabin::J, Cabin::Y};
    for (int f = 0; f < static_cast<int>(flights.size()); ++f) {
        int remaining = flights[f].available_seats;
        for (Cabin cabin : cabin_order) {
            const int seats = std::min(cabinAvailability(flights[f], cabin), remaining);
            for (int s = 1; s <= seats; ++s) {
                SeatNode seat;
                seat.flight_index = f;
                seat.cabin = cabin;
                seat.seat_id = flights[f].flight_id + "_" + cabinToString(cabin) + "_Seat" + std::to_string(s);
                graph.seats.push_back(seat);
            }
            remaining -= seats;
            if (remaining <= 0) break;
        }
    }

    for (int p = 0; p < static_cast<int>(passengers.size()); ++p) {
        for (int s = 0; s < static_cast<int>(graph.seats.size()); ++s) {
            const auto& seat = graph.seats[s];
            const int f = seat.flight_index;
            if (f < 0 || !matrix[p][f].feasible) {
                continue;
            }
            const double score = CompatibilityMatrixBuilder::scorePassengerFlightSeat(
                passengers[p], flights[f], seat.cabin, rules);
            if (score > 0.0) {
                graph.adjacency[p].push_back({p, s, score});
            }
        }
    }

    return graph;
}

} // namespace airline
