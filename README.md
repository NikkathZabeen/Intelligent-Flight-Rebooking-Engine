# Airline Passenger Re-accommodation Optimization Engine

Pure C++17 implementation of the algorithmic core for passenger re-accommodation after a flight schedule change.

It includes:

- Passenger ranking in `O(N log N)`.
- Flight ranking in `O(M log M)`.
- Passenger-flight compatibility matrix in `O(N*M)`.
- Seat-expanded weighted bipartite graph using adjacency lists.
- Solution A with Hungarian assignment and Min-Cost Max-Flow.
- Solution B with optional OR-Tools MIP code behind `-DUSE_ORTOOLS`.
- Final assignment, unassigned passenger, statistics, and complexity reports.
- Synthetic datasets: small `100x10`, medium `1000x50`, large `10000x500`.

## Build

```powershell
cmake -S . -B build
cmake --build build --config Release
```

Or with a direct compiler call:

```powershell
g++ -std=c++17 -O2 Main.cpp PassengerRanking.cpp FlightRanking.cpp CompatibilityMatrix.cpp GraphBuilder.cpp Hungarian.cpp MinCostMaxFlow.cpp Optimizer.cpp ReportGenerator.cpp -o reaccommodation_engine
```

## Run

```powershell
.\build\Release\reaccommodation_engine.exe small both
.\build\Release\reaccommodation_engine.exe medium mcmf
.\build\Release\reaccommodation_engine.exe large mcmf
```

Arguments:

```text
reaccommodation_engine [small|medium|large] [hungarian|mcmf|both|ortools|all] [seed]
```

The default is:

```text
reaccommodation_engine small both 42
```

## OR-Tools

`Optimizer.cpp` contains a real OR-Tools MIP implementation for decision variables `x[i][j]`, passenger assignment constraints, flight capacity constraints, hard-constraint filtering, and objective maximization.

The default build does not require OR-Tools. To enable it, compile with `-DUSE_ORTOOLS` and link your local OR-Tools distribution.
