#!/bin/bash

# Compile first
echo "Compiling..."
make

if [ $? -ne 0 ]; then
    echo "Compilation failed!"
    exit 1
fi

echo "Starting Simulation..."

# Launch Main Simulation (Shared Memory + Map) in background
./bin/spy_simulation &
PID_SIM=$!
sleep 1 # Wait for SHM creation

./bin/timer &
PID_TIMER=$!

# Launch Citizen Manager
./bin/citizen_manager &
PID_CIT=$!

# Launch Enemy Spy Network (Spies + Officer)
./bin/enemy_spy_network &
PID_NET=$!

# Launch Enemy Country (Encryption Receiver)
./bin/enemy_country &
PID_COUNTRY=$!

./bin/monitor &
PID_MONITOR=$!

# Launch Counter Intelligence Officer (Optional/If implemented)
# ./bin/counterintelligence_officer &
# PID_OFF=$!

echo "All processes started."
echo "Press Ctrl+C to stop all."

# Trap SIGINT to kill all children
trap "kill $PID_SIM $PID_CIT $PID_NET $PID_COUNTRY $PID_MONITOR $PID_TIMER; exit" SIGINT

wait
