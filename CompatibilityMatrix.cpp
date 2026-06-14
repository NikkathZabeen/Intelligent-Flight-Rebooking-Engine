#include "Reaccommodation.hpp"

namespace airline {

namespace {

int lookupScore(const std::unordered_map<std::string, int>& table, const std::string& key) {
    auto it = table.find(key);
    return it == table.end() ? 0 : it->second;
}

bool containsAllHardSsr(
    const Passenger& passenger,
    const Flight& flight,
    const BusinessRules& rules,
    std::string& reason) {
    for (const auto& code : passenger.ssr_codes) {
        if (rules.hard_ssr_codes.count(code) && !flight.ssr_support.count(code)) {
            reason = "missing hard SSR " + code;
            return false;
        }
    }
    return true;
}

bool bookingClassAllowed(
    const Passenger& passenger,
    const Flight& flight,
    const BusinessRules& rules,
    std::string& reason) {
    if (!rules.strict_booking_class_match || flight.accepted_booking_classes.empty()) {
        return true;
    }
    if (flight.accepted_booking_classes.count("*") ||
        flight.accepted_booking_classes.count(passenger.booking_class)) {
        return true;
    }
    reason = "booking class not accepted";
    return false;
}

bool connectionFeasible(
    const Passenger& passenger,
    const Flight& flight,
    const BusinessRules& rules,
    std::string& reason) {
    if (flight.number_of_stops <= passenger.number_of_connections + rules.max_connection_increase) {
        return true;
    }
    reason = "connection increase exceeds policy";
    return false;
}

bool delayFeasible(
    const Passenger& passenger,
    const Flight& flight,
    const BusinessRules& rules,
    std::string& reason) {
    const int delay = std::max(0, flight.arrival_time - passenger.original_arrival_time);
    if (delay <= rules.max_arrival_delay_minutes) {
        return true;
    }
    reason = "arrival delay exceeds policy";
    return false;
}

double cabinCompatibilityScore(Cabin requested, Cabin assigned) {
    const int diff = cabinRank(assigned) - cabinRank(requested);
    if (diff == 0) return 450.0;
    if (diff > 0) return 520.0 + diff * 35.0; // upgrade.
    return 450.0 + diff * 240.0;              // downgrade penalty.
}

double classCompatibilityScore(const Passenger& passenger, const Flight& flight, const BusinessRules& rules) {
    const int base = lookupScore(rules.booking_class_score, passenger.booking_class);
    if (flight.accepted_booking_classes.empty() ||
        flight.accepted_booking_classes.count("*") ||
        flight.accepted_booking_classes.count(passenger.booking_class)) {
        return std::min(160, base / 2 + 30);
    }
    return -80.0;
}

double ssrCompatibilityScore(const Passenger& passenger, const Flight& flight, const BusinessRules& rules) {
    double score = 0.0;
    for (const auto& code : passenger.ssr_codes) {
        if (flight.ssr_support.count(code)) {
            score += lookupScore(rules.ssr_score, code) * 0.8;
        } else {
            score -= rules.hard_ssr_codes.count(code) ? 10000.0 : 35.0;
        }
    }
    return score;
}

double ancillaryScore(const Passenger& passenger, const Flight& flight, const BusinessRules& rules) {
    double score = 0.0;
    for (const auto& service : passenger.paid_services) {
        if (flight.ancillary_support.count(service)) {
            score += lookupScore(rules.paid_service_score, service);
        } else {
            score -= 20.0;
        }
    }
    return score;
}

} // namespace

bool CompatibilityMatrixBuilder::cabinAssignmentAllowed(
    Cabin requested,
    Cabin assigned,
    const BusinessRules& rules) {
    if (cabinRank(assigned) >= cabinRank(requested)) {
        return true;
    }
    return rules.allow_downgrades &&
           (cabinRank(requested) - cabinRank(assigned) <= rules.max_downgrade_steps);
}

double CompatibilityMatrixBuilder::scorePassengerFlightSeat(
    const Passenger& passenger,
    const Flight& flight,
    Cabin assigned_cabin,
    const BusinessRules& rules) {
    if (!cabinAssignmentAllowed(passenger.cabin, assigned_cabin, rules)) {
        return NEG_INF;
    }

    std::string reason;
    if (!containsAllHardSsr(passenger, flight, rules, reason) ||
        !bookingClassAllowed(passenger, flight, rules, reason) ||
        !connectionFeasible(passenger, flight, rules, reason) ||
        !delayFeasible(passenger, flight, rules, reason)) {
        return NEG_INF;
    }

    const int delay = std::max(0, flight.arrival_time - passenger.original_arrival_time);
    const double arrival_component = std::max(0.0, 500.0 - delay);
    const double connection_component = std::max(0.0, 180.0 - flight.number_of_stops * 70.0);
    const double loyalty_component = lookupScore(rules.loyalty_score, passenger.loyalty_level) * 0.55;

    return arrival_component +
           cabinCompatibilityScore(passenger.cabin, assigned_cabin) +
           classCompatibilityScore(passenger, flight, rules) +
           ssrCompatibilityScore(passenger, flight, rules) +
           connection_component +
           loyalty_component +
           ancillaryScore(passenger, flight, rules);
}

CompatibilityCell CompatibilityMatrixBuilder::scorePassengerFlight(
    const Passenger& passenger,
    const Flight& flight,
    const BusinessRules& rules) {
    if (flight.available_seats <= 0) {
        return {NEG_INF, Cabin::Y, false, "no available seats"};
    }

    std::string reason;
    if (!containsAllHardSsr(passenger, flight, rules, reason) ||
        !bookingClassAllowed(passenger, flight, rules, reason) ||
        !connectionFeasible(passenger, flight, rules, reason) ||
        !delayFeasible(passenger, flight, rules, reason)) {
        return {NEG_INF, Cabin::Y, false, reason};
    }

    double best_score = NEG_INF;
    Cabin best_cabin = Cabin::Y;
    for (const auto& [cabin, count] : flight.cabin_availability) {
        if (count <= 0 || !cabinAssignmentAllowed(passenger.cabin, cabin, rules)) {
            continue;
        }
        const double score = scorePassengerFlightSeat(passenger, flight, cabin, rules);
        if (score > best_score) {
            best_score = score;
            best_cabin = cabin;
        }
    }

    if (best_score <= NEG_INF / 2) {
        return {NEG_INF, Cabin::Y, false, "no compatible cabin inventory"};
    }
    return {best_score, best_cabin, true, "feasible"};
}

CompatibilityMatrix CompatibilityMatrixBuilder::build(
    const std::vector<Passenger>& passengers,
    const std::vector<Flight>& flights,
    const BusinessRules& rules) {
    CompatibilityMatrix matrix(passengers.size(), std::vector<CompatibilityCell>(flights.size()));
    for (int i = 0; i < static_cast<int>(passengers.size()); ++i) {
        for (int j = 0; j < static_cast<int>(flights.size()); ++j) {
            matrix[i][j] = scorePassengerFlight(passengers[i], flights[j], rules);
        }
    }
    return matrix;
}

} // namespace airline
