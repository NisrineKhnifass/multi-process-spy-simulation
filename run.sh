#!/bin/bash

echo "Compiling..."
make apps

if [ $? -ne 0 ]; then
    echo "Compilation failed!"
    exit 1
fi

echo "Starting Simulation..."

cleanup() {
    echo "Stopping all processes..."
    kill $PID_SIM $PID_TIMER $PID_CIT $PID_NET $PID_COUNTRY $PID_MONITOR 2>/dev/null
    exit
}

trap cleanup SIGINT

./bin/spy_simulation --turn-ms 100 --seed 42 &
PID_SIM=$!
sleep 1 

./bin/timer --turn-ms 100 &
PID_TIMER=$!

./bin/citizen_manager &
PID_CIT=$!

./bin/enemy_spy_network &
PID_NET=$!

./bin/enemy_country &
PID_COUNTRY=$!

./bin/monitor &
PID_MONITOR=$!

echo "All processes started."
echo "Press Ctrl+C to stop all."

wait $PID_SIM $PID_TIMER $PID_CIT $PID_NET $PID_COUNTRY $PID_MONITOR
