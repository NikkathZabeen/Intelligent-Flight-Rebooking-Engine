#include "Reaccommodation.hpp"

namespace airline {

namespace {

int totalCabinSeats(const Flight& flight) {
    int total = 0;
    for (const auto& [_, count] : flight.cabin_availability) {
        total += count;
    }
    return total;
}

int cabinSeats(const Flight& flight, Cabin cabin) {
    auto it = flight.cabin_availability.find(cabin);
    return it == flight.cabin_availability.end() ? 0 : it->second;
}

} // namespace

double FlightRanking::scoreFlight(const Flight& flight, int target_arrival_time) {
    const int delay = std::max(0, flight.arrival_time - target_arrival_time);

    const double arrival_score = std::max(0.0, 800.0 - delay * 1.2);
    const double cabin_preservation_score =
        cabinSeats(flight, Cabin::F) * 12.0 +
        cabinSeats(flight, Cabin::J) * 7.0 +
        cabinSeats(flight, Cabin::Y) * 2.0;
    const double seat_availability_score = std::min(250, totalCabinSeats(flight) * 4);
    const double connection_quality_score = std::max(0, 180 - flight.number_of_stops * 90);
    const double ancillary_support_score = static_cast<double>(flight.ancillary_support.size()) * 18.0;
    const double direct_flight_bonus = flight.number_of_stops == 0 ? 150.0 : 0.0;

    return arrival_score +
           cabin_preservation_score +
           seat_availability_score +
           connection_quality_score +
           ancillary_support_score +
           direct_flight_bonus;
}

std::vector<FlightRank> FlightRanking::rankFlights(
    const std::vector<Flight>& flights,
    int target_arrival_time) {
    std::vector<FlightRank> ranked;
    ranked.reserve(flights.size());

    for (int i = 0; i < static_cast<int>(flights.size()); ++i) {
        ranked.push_back({i, scoreFlight(flights[i], target_arrival_time)});
    }

    std::sort(ranked.begin(), ranked.end(), [&](const FlightRank& lhs, const FlightRank& rhs) {
        if (lhs.score != rhs.score) return lhs.score > rhs.score;
        return flights[lhs.flight_index].arrival_time < flights[rhs.flight_index].arrival_time;
    });

    return ranked;
}

} // namespace airline
