cmake_minimum_required(VERSION 3.12)
project(AirlineReaccommodationEngine LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(reaccommodation_engine
    Main.cpp
    PassengerRanking.cpp
    FlightRanking.cpp
    CompatibilityMatrix.cpp
    GraphBuilder.cpp
    Hungarian.cpp
    MinCostMaxFlow.cpp
    Optimizer.cpp
    ReportGenerator.cpp
)

target_compile_options(reaccommodation_engine PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:/W4>
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -pedantic>
)

# Optional OR-Tools build:
# cmake -S . -B build -DUSE_ORTOOLS=ON
# Then add your local OR-Tools include/library configuration below or through CMAKE_PREFIX_PATH.
option(USE_ORTOOLS "Compile the optional OR-Tools MIP implementation" OFF)
if(USE_ORTOOLS)
    target_compile_definitions(reaccommodation_engine PRIVATE USE_ORTOOLS)
endif()
