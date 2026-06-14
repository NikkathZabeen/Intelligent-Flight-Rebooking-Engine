#include "Reaccommodation.hpp"

namespace airline {

std::string cabinToString(Cabin cabin) {
    switch (cabin) {
        case Cabin::F: return "F";
        case Cabin::J: return "J";
        case Cabin::Y: return "Y";
    }
    return "Y";
}

Cabin cabinFromString(const std::string& value) {
    if (value == "F") return Cabin::F;
    if (value == "J") return Cabin::J;
    return Cabin::Y;
}

int cabinRank(Cabin cabin) {
    return static_cast<int>(cabin);
}

namespace {

int lookupScore(const std::unordered_map<std::string, int>& table, const std::string& key) {
    auto it = table.find(key);
    return it == table.end() ? 0 : it->second;
}

int cabinScore(Cabin cabin) {
    switch (cabin) {
        case Cabin::F: return 300;
        case Cabin::J: return 220;
        case Cabin::Y: return 100;
    }
    return 0;
}

} // namespace

double PassengerRanking::scorePassenger(const Passenger& passenger, const BusinessRules& rules) {
    int ssr_score = 0;
    for (const auto& code : passenger.ssr_codes) {
        ssr_score += lookupScore(rules.ssr_score, code);
    }

    const int class_score = lookupScore(rules.booking_class_score, passenger.booking_class);
    const int connection_score = passenger.number_of_connections * 65;

    int paid_service_score = 0;
    for (const auto& service : passenger.paid_services) {
        paid_service_score += lookupScore(rules.paid_service_score, service);
    }

    const int booking_type_score = lookupScore(rules.booking_type_score, passenger.booking_type);
    const int pax_count_score = std::min(8, passenger.number_of_passengers) * 25;
    const int loyalty_score = lookupScore(rules.loyalty_score, passenger.loyalty_level);

    return ssr_score +
           cabinScore(passenger.cabin) +
           class_score +
           connection_score +
           paid_service_score +
           booking_type_score +
           pax_count_score +
           loyalty_score;
}

std::vector<PassengerRank> PassengerRanking::rankPassengers(
    const std::vector<Passenger>& passengers,
    const BusinessRules& rules) {
    std::vector<PassengerRank> ranked;
    ranked.reserve(passengers.size());

    for (int i = 0; i < static_cast<int>(passengers.size()); ++i) {
        ranked.push_back({i, scorePassenger(passengers[i], rules)});
    }

    std::sort(ranked.begin(), ranked.end(), [&](const PassengerRank& lhs, const PassengerRank& rhs) {
        if (lhs.score != rhs.score) return lhs.score > rhs.score;
        return passengers[lhs.passenger_index].pnr_id < passengers[rhs.passenger_index].pnr_id;
    });

    return ranked;
}

} // namespace airline
