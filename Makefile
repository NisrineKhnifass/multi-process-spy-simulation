###############################################################################
# Project — "A License to Kill"
# Makefile with two build modes:
#
#  1) Demo mode (default target "demo")
#     - Uses a hidden precompiled library to access shared memory
#     - Used to run the provided Ncurses monitor + demo writer without exposing
#       internal shared memory implementation to students
#
#  2) Student mode ("apps")
#     - Students replace backend_shm.c with their own implementation
#     - All espionage processes + monitor are compiled using students’ backend
#
###############################################################################

# ---- Compiler / flags -------------------------------------------------------
.PHONY: run_all

CC       = gcc
CPPFLAGS = -Iinclude                              # Header include path
CFLAGS   = -std=c11 -Wall -Wextra -Wpedantic      # Warning and standard flags
CFLAGS  += -D_POSIX_C_SOURCE=200809L              # Enable POSIX features
LDFLAGS  = -pthread -lncurses                     # Required system libraries

# Debug vs Release mode
ifeq ($(RELEASE),1)
  CFLAGS := -O2 -DNDEBUG                          # Optimized binary
else
  CFLAGS += -g                                    # Debug symbols
endif

# Linux-only: add real-time library for shm/semaphores
UNAME_S := $(shell uname -s)
ifeq ($(UNAME_S),Linux)
  LDFLAGS += -lrt
endif

# ---- Directories ------------------------------------------------------------
SRC_DIR = src
OBJ_DIR = obj
BIN_DIR = bin
LIB_DIR = lib
SCR_DIR = scripts

# ---- Hidden demo library (not provided to students) -------------------------
LIB_DEMO    = $(LIB_DIR)/libbackend_shm_demo.a
LDLIBS_DEMO = -L$(LIB_DIR) -lbackend_shm_demo

# ---- Source files -----------------------------------------------------------
# API between UI and backend
API_SRCS = \
  api/spy_monitor_api.c

# UI monitor (Ncurses) + loader
MONITOR_MAIN = \
  monitor/main.c \
  monitor/spy_monitor.c \
  api/monitor_backend_loader_shm.c

# Demo writer: writes fake data into shared memory for testing
WRITER_MAIN = demo/shm_demo_writer.c

# Example backend for demo only (uses the hidden library)
BACKEND_EXAMPLE = backend/backend_shm_example.c

# Student backend (initially incomplete!)
BACKEND_APPS = backend/backend_shm.c

# Espionage application processes (students' code)
PROC_SRCS = \
  processes/spy_simulation.c \
  processes/citizen_manager.c \
  processes/enemy_spy_network.c \
  processes/counterintelligence_officer.c \
  processes/enemy_country.c \
  processes/timer.c

# ---- Automatic object naming -----------------------------------------------
to_obj = $(addprefix $(OBJ_DIR)/,$(1:.c=.o))

API_OBJS          = $(call to_obj,$(API_SRCS))
MONITOR_MAIN_OBJS = $(call to_obj,$(MONITOR_MAIN))
WRITER_MAIN_OBJS  = $(call to_obj,$(WRITER_MAIN))
BACKEND_EX_OBJS   = $(call to_obj,$(BACKEND_EXAMPLE))
BACKEND_APPS_OBJS = $(call to_obj,$(BACKEND_APPS))
PROC_OBJS         = $(call to_obj,$(PROC_SRCS))

# ---- Final binaries ---------------------------------------------------------
# DEMO BINARIES (use backend example + hidden library)
DEMO_MONITOR_BIN = $(BIN_DIR)/demo_monitor
DEMO_WRITER_BIN  = $(BIN_DIR)/demo_writer

# APPS BINARIES (use students’ backend implementation)
MONITOR_BIN = $(BIN_DIR)/monitor
SPY_SIMULATION_BIN = $(BIN_DIR)/spy_simulation
CITIZEN_MANAGER_BIN = $(BIN_DIR)/citizen_manager
ENEMY_SPY_NETWORK_BIN = $(BIN_DIR)/enemy_spy_network
COUNTERINTELLIGENCE_OFFICER_BIN = $(BIN_DIR)/counterintelligence_officer
ENEMY_COUNTRY_BIN = $(BIN_DIR)/enemy_country
TIMER_BIN = $(BIN_DIR)/timer

# ---- Default: Build everything ---------------------------------------------
.PHONY: all demo apps run_demo clean distclean dirs test-m1 test-m2 test-m3

all: demo apps

# ---- DEMO MODE -------------------------------------------------------------
demo: dirs $(DEMO_MONITOR_BIN) $(DEMO_WRITER_BIN)

$(DEMO_MONITOR_BIN): $(MONITOR_MAIN_OBJS) $(API_OBJS) $(BACKEND_EX_OBJS) | $(LIB_DEMO)
	$(CC) -o $@ $^ $(LDFLAGS) $(LDLIBS_DEMO)

$(DEMO_WRITER_BIN): $(WRITER_MAIN_OBJS) $(API_OBJS) $(BACKEND_EX_OBJS) | $(LIB_DEMO)
	$(CC) -o $@ $^ $(LDFLAGS) $(LDLIBS_DEMO)

# Build hidden library (if script exists)
$(LIB_DEMO):
	@if [ -f "$(SCR_DIR)/create_demo_lib.sh" ]; then \
	  echo ">> Building demo library..."; \
	  bash "$(SCR_DIR)/create_demo_lib.sh"; \
	else \
	  echo "[ERROR] Demo library missing. Provide libbackend_shm_demo.a or creation script."; \
	  exit 1; \
	fi

# ---- APPLICATION MODE ------------------------------------------------------
apps: dirs \
	$(MONITOR_BIN) \
	$(SPY_SIMULATION_BIN) \
	$(CITIZEN_MANAGER_BIN) \
	$(ENEMY_SPY_NETWORK_BIN) \
	$(COUNTERINTELLIGENCE_OFFICER_BIN) \
	$(ENEMY_COUNTRY_BIN) \
	$(TIMER_BIN)

# NOTE: UI and all processes link ONLY with student backend
$(MONITOR_BIN): $(MONITOR_MAIN_OBJS) $(API_OBJS) $(BACKEND_APPS_OBJS)
	$(CC) -o $@ $^ $(LDFLAGS)

$(SPY_SIMULATION_BIN): $(call to_obj,processes/spy_simulation.c) $(BACKEND_APPS_OBJS)
	$(CC) -o $@ $^ $(LDFLAGS)

$(CITIZEN_MANAGER_BIN): $(call to_obj,processes/citizen_manager.c) $(BACKEND_APPS_OBJS)
	$(CC) -o $@ $^ $(LDFLAGS)

$(ENEMY_SPY_NETWORK_BIN): $(call to_obj,processes/enemy_spy_network.c) $(BACKEND_APPS_OBJS)
	$(CC) -o $@ $^ $(LDFLAGS)

$(COUNTERINTELLIGENCE_OFFICER_BIN): $(call to_obj,processes/counterintelligence_officer.c) $(BACKEND_APPS_OBJS)
	$(CC) -o $@ $^ $(LDFLAGS)

$(ENEMY_COUNTRY_BIN): $(call to_obj,processes/enemy_country.c) $(BACKEND_APPS_OBJS)
	$(CC) -o $@ $^ $(LDFLAGS)

$(TIMER_BIN): $(call to_obj,processes/timer.c) $(BACKEND_APPS_OBJS)
	$(CC) -o $@ $^ $(LDFLAGS)

# ---- Generic .c -> .o rule -------------------------------------------------
$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

# ---- Utilities --------------------------------------------------------------
dirs:
	@mkdir -p $(OBJ_DIR) $(BIN_DIR)

# Quick way to run the demo (writes demo SHM + opens monitor)
run_demo: $(DEMO_WRITER_BIN) $(DEMO_MONITOR_BIN)
	@echo "Starting demo mode..."
	@$(DEMO_WRITER_BIN) & sleep 1; $(DEMO_MONITOR_BIN)

clean:
	@rm -rf $(OBJ_DIR) $(BIN_DIR)

distclean: clean

