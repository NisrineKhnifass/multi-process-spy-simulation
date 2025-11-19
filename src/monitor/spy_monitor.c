/**
 * @file spy_monitor.c
 * @brief Ncurses monitor implementation (UI-only, backend-agnostic)
 */

#include "spy_monitor.h"
#include <stdlib.h>
#include <string.h>

/*
 * PRIVATE UTILITY FUNCTIONS
 */

static int get_character_color(character_type_t type) {
    switch (type) {
        case CHARACTER_CITIZEN:                   return COLOR_PAIR(COLOR_CITIZEN);
        case CHARACTER_SPY_AGENT:                 return COLOR_PAIR(COLOR_SPY_AGENT);
        case CHARACTER_SPY_AGENT_LICENSE_TO_KILL: return COLOR_PAIR(COLOR_SPY_LICENSE);
        case CHARACTER_CASE_OFFICER:              return COLOR_PAIR(COLOR_CASE_OFFICER);
        case CHARACTER_COUNTER_OFFICER:           return COLOR_PAIR(COLOR_COUNTER_OFFICER);
        default:                                  return COLOR_PAIR(COLOR_CITIZEN);
    }
}

static int get_building_color(building_type_t type) {
    switch (type) {
        case BUILDING_CITY_HALL:   return COLOR_PAIR(COLOR_BUILDING_HALL);
        case BUILDING_COMPANY:     return COLOR_PAIR(COLOR_BUILDING_COMPANY);
        case BUILDING_SUPERMARKET: return COLOR_PAIR(COLOR_BUILDING_MARKET);
        case BUILDING_RESIDENTIAL: return COLOR_PAIR(COLOR_BUILDING_HOME);
        default:                   return 0;
    }
}

static const char *get_building_icon(building_type_t type) {
    switch (type) {
        case BUILDING_CITY_HALL:   return "[H]";
        case BUILDING_COMPANY:     return "<C>";
        case BUILDING_SUPERMARKET: return "{S}";
        case BUILDING_RESIDENTIAL: return "(R)";
        default:                   return " . ";
    }
}

static const char *get_character_symbol(character_type_t type) {
    switch (type) {
        case CHARACTER_CITIZEN:                   return "c";
        case CHARACTER_SPY_AGENT:                 return "s";
        case CHARACTER_SPY_AGENT_LICENSE_TO_KILL: return "S";
        case CHARACTER_CASE_OFFICER:              return "O";
        case CHARACTER_COUNTER_OFFICER:           return "X";
        default:                                  return "?";
    }
}

/* Helpers to optionally draw grid elements */
static void draw_hrun(WINDOW *w, bool on, int n) {
    if (on) { 
        for (int i = 0; i < n; ++i) 
            waddch(w, ACS_HLINE); 
    } else { 
        for (int i = 0; i < n; ++i) 
            waddch(w, ' '); 
    }
}

static void draw_vsep(WINDOW *w, bool on) { 
    waddch(w, on ? ACS_VLINE : ' '); 
}

static void draw_ch(WINDOW *w, chtype ch, bool on) { 
    waddch(w, on ? ch : ' '); 
}

/*
 * INIT AND TEARDOWN
 */

void spy_monitor_init_colors(void) {
    start_color();
    use_default_colors();

    /* Characters */
    init_pair(COLOR_CITIZEN,          COLOR_WHITE,  -1);
    init_pair(COLOR_SPY_AGENT,        COLOR_RED,    -1);
    init_pair(COLOR_SPY_LICENSE,      COLOR_MAGENTA,-1);
    init_pair(COLOR_CASE_OFFICER,     COLOR_YELLOW, -1);
    init_pair(COLOR_COUNTER_OFFICER,  COLOR_GREEN,  -1);

    /* Buildings */
    init_pair(COLOR_BUILDING_HALL,    COLOR_CYAN,   -1);
    init_pair(COLOR_BUILDING_COMPANY, COLOR_BLUE,   -1);
    init_pair(COLOR_BUILDING_MARKET,  COLOR_GREEN,  -1);
    init_pair(COLOR_BUILDING_HOME,    COLOR_YELLOW, -1);

    /* Messages */
    init_pair(COLOR_INFO,             COLOR_CYAN,   -1);
    init_pair(COLOR_WARNING,          COLOR_YELLOW, -1);
    init_pair(COLOR_ALERT,            COLOR_RED,    -1);
}

spy_monitor_t *spy_monitor_create(spy_monitor_api_t *api) {
    if (!api) return NULL;

    spy_monitor_t *monitor = calloc(1, sizeof(spy_monitor_t));
    if (!monitor) return NULL;

    monitor->api = api;
    monitor->selected_character = -1;
    monitor->log_scroll_offset = 0;
    monitor->is_running = true;
    monitor->paused = false;

    /* Defaults */
    monitor->config.show_grid = true;
    monitor->config.show_character_ids = false;
    monitor->config.show_health_bars = true;
    monitor->config.auto_scroll_logs = true;
    monitor->config.highlight_suspects = true;
    monitor->config.show_mailbox = false;
    monitor->config.refresh_rate_ms = 100;

    /* Ncurses */
    monitor->win_main = initscr();
    if (!monitor->win_main) { free(monitor); return NULL; }

    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    nodelay(stdscr, TRUE);
    curs_set(0);

    spy_monitor_init_colors();

    int max_y, max_x; getmaxyx(stdscr, max_y, max_x);

    int map_height  = 24;
    int map_width   = 60;
    int info_height = 13;
    int stats_height= 10;
    int logs_height = max_y - map_height - 4;
    if (logs_height < 5) logs_height = 5;

    monitor->win_status = newwin(2,               max_x,            0,              0);
    monitor->win_map    = newwin(map_height,      map_width,        2,              0);
    monitor->win_info   = newwin(info_height,     max_x - map_width,2,              map_width);
    monitor->win_stats  = newwin(stats_height,    max_x - map_width,2 + info_height,map_width);
    monitor->win_logs   = newwin(logs_height,     max_x,            map_height + 2, 0);
    monitor->win_help   = newwin(2,               max_x,            max_y - 2,      0);

    box(monitor->win_map,  0, 0);
    box(monitor->win_info, 0, 0);
    box(monitor->win_stats,0, 0);
    box(monitor->win_logs, 0, 0);

    return monitor;
}

void spy_monitor_destroy(spy_monitor_t *monitor) {
    if (!monitor) return;

    if (monitor->win_help)   delwin(monitor->win_help);
    if (monitor->win_logs)   delwin(monitor->win_logs);
    if (monitor->win_stats)  delwin(monitor->win_stats);
    if (monitor->win_info)   delwin(monitor->win_info);
    if (monitor->win_map)    delwin(monitor->win_map);
    if (monitor->win_status) delwin(monitor->win_status);

    endwin();

    /* The monitor owns the API pointer: destroy if backend provides it */
    if (monitor->api && monitor->api->destroy) {
        monitor->api->destroy(monitor->api);
    }
    monitor->api = NULL;

    free(monitor);
}

/* 
 * STATUS BAR
 */

void spy_monitor_draw_status(spy_monitor_t *monitor) {
    if (!monitor || !monitor->win_status) return;

    simulation_state_t state;
    if (monitor->api->get_simulation_state(monitor->api->context, &state) != 0) {
        return;
    }
    werase(monitor->win_status);

    wattron(monitor->win_status, A_BOLD);
    mvwprintw(monitor->win_status, 0,  2, "Turn: %4u/2016", state.current_turn);
    mvwprintw(monitor->win_status, 0, 20, "Day:  %2u",      state.day + 1);
    mvwprintw(monitor->win_status, 0, 32, "Time: %02u:%02u",state.hour, state.minute);
    wattroff(monitor->win_status, A_BOLD);

    int color = state.is_running ? COLOR_PAIR(COLOR_INFO) : COLOR_PAIR(COLOR_ALERT);
    wattron(monitor->win_status, color);
    mvwprintw(monitor->win_status, 0, 50, "[%s]", state.is_running ? "RUNNING" : "FINISHED");
    wattroff(monitor->win_status, color);

    if (state.network_dissolved) {
        wattron(monitor->win_status, COLOR_PAIR(COLOR_ALERT) | A_BOLD);
        mvwprintw(monitor->win_status, 0, 65, "*** NETWORK DISSOLVED ***");
        wattroff(monitor->win_status, COLOR_PAIR(COLOR_ALERT) | A_BOLD);
    }

    if (monitor->paused) {
        wattron(monitor->win_status, COLOR_PAIR(COLOR_WARNING) | A_BOLD);
        mvwprintw(monitor->win_status, 1, 2, "[PAUSED]");
        wattroff(monitor->win_status, COLOR_PAIR(COLOR_WARNING) | A_BOLD);
    }

    wrefresh(monitor->win_status);
}

/* 
 * DRAWING CITY MAP
 */

void spy_monitor_draw_map(spy_monitor_t *monitor) {
    if (!monitor || !monitor->win_map) return;

    const bool grid = monitor->config.show_grid;

    werase(monitor->win_map);
    box(monitor->win_map, 0, 0);

    wattron(monitor->win_map, A_BOLD | COLOR_PAIR(COLOR_INFO));
    mvwprintw(monitor->win_map, 0, 2, " CITY MAP (7x7) ");
    wattroff(monitor->win_map, A_BOLD | COLOR_PAIR(COLOR_INFO));

    const int start_y = 2;
    const int start_x = 3;
    const int cell_width  = 7;
    const int cell_height = 2;

    /* Column header */
    wattron(monitor->win_map, A_DIM);
    for (int x = 0; x < CITY_SIZE; x++) {
        int col_pos = start_x + (grid ? 1 : 0) + x * (cell_width + (grid ? 1 : 0)) + cell_width / 2;
        mvwprintw(monitor->win_map, start_y - 1, col_pos, "%d", x);
    }
    wattroff(monitor->win_map, A_DIM);

    /* Top grid line */
    wmove(monitor->win_map, start_y, start_x);
    draw_ch(monitor->win_map, ACS_ULCORNER, grid);
    for (int x = 0; x < CITY_SIZE; x++) {
        draw_hrun(monitor->win_map, grid, cell_width);
        if (x < CITY_SIZE - 1) draw_ch(monitor->win_map, ACS_TTEE, grid);
    }
    draw_ch(monitor->win_map, ACS_URCORNER, grid);

    for (int y = 0; y < CITY_SIZE; y++) {
        /* Row label */
        wattron(monitor->win_map, A_DIM);
        mvwprintw(monitor->win_map, start_y + 1 + y * (cell_height + 1), start_x - 2, "%d", y);
        wattroff(monitor->win_map, A_DIM);

        /* Row 1: building icon */
        int row1_y = start_y + 1 + y * (cell_height + 1);
        wmove(monitor->win_map, row1_y, start_x);
        draw_vsep(monitor->win_map, grid);

        for (int x = 0; x < CITY_SIZE; x++) {
            position_t pos = (position_t){x, y};
            building_info_t building;
            bool have_building = (monitor->api->get_building_at(monitor->api->context, pos, &building) == 0);

            char content[8];  /* 7 + '\0' */
            if (have_building) {
                if (building.type != BUILDING_NONE) {
                    const char *icon = get_building_icon(building.type);
                    snprintf(content, sizeof(content), "  %s  ", icon);
                } else {
                    snprintf(content, sizeof(content), "   .   ");
                }
            } else {
                snprintf(content, sizeof(content), "       ");
            }

            if (have_building && building.type != BUILDING_NONE) {
                int bcol = get_building_color(building.type);
                wattron(monitor->win_map, bcol | A_BOLD);
                wprintw(monitor->win_map, "%s", content);
                wattroff(monitor->win_map, bcol | A_BOLD);
            } else {
                wprintw(monitor->win_map, "%s", content);
            }

            draw_vsep(monitor->win_map, grid);
        }

        /* Row 2: occupancy / characters */
        int row2_y = start_y + 2 + y * (cell_height + 1);
        wmove(monitor->win_map, row2_y, start_x);
        draw_vsep(monitor->win_map, grid);

        for (int x = 0; x < CITY_SIZE; x++) {
            position_t pos = (position_t){x, y};
            building_info_t building;
            char content[8];  /* 7 + '\0' */
            bool use_color = false;
            int  color_attr = 0;
            bool mailbox_here = false;

            int count = monitor->api->get_characters_count_at(monitor->api->context, pos);
            bool have_building = (monitor->api->get_building_at(monitor->api->context, pos, &building) == 0);

            if (have_building) {
                mailbox_here = (monitor->config.show_mailbox && building.has_mailbox);

                if (count > 0) {
                    if (count <= 9) snprintf(content, sizeof(content), "  (%d)  ", count);
                    else            snprintf(content, sizeof(content), " (%2d)  ", count);

                    use_color = true;
                    color_attr = (count > 3) ? (COLOR_PAIR(COLOR_WARNING) | A_BOLD) : A_BOLD;
                } else if (building.type != BUILDING_NONE) {
                    int occ = building.current_occupancy;
                    int cap = building.capacity;

                    if (occ <= 9 && cap <= 9) {
                        snprintf(content, sizeof(content), " %d/%d   ", occ, cap);
                    } else if (occ <= 9 && cap >= 10) {
                        snprintf(content, sizeof(content), " %d/%2d  ", occ, cap);
                    } else {
                        snprintf(content, sizeof(content), " %2d/%2d ", occ, cap);
                    }

                    /* Ensure exactly 7 chars */
                    content[7] = '\0';
                    int len = (int)strlen(content);
                    while (len < 7) content[len++] = ' ';
                    content[7] = '\0';

                    use_color = true;
                    color_attr = A_DIM;
                } else {
                    snprintf(content, sizeof(content), "       ");
                }
            } else {
                snprintf(content, sizeof(content), "       ");
            }

            if (use_color) {
                wattron(monitor->win_map, color_attr);
            }
            wprintw(monitor->win_map, "%s", content);
            if (use_color) {
                wattroff(monitor->win_map, color_attr);
            }
            if (mailbox_here) {
                int cur_y, cur_x; getyx(monitor->win_map, cur_y, cur_x);
                mvwaddch(monitor->win_map, cur_y, cur_x - 1, (grid ? ACS_DIAMOND : '*') | COLOR_PAIR(COLOR_ALERT) | A_BOLD);
                wmove(monitor->win_map, cur_y, cur_x);
            }

            draw_vsep(monitor->win_map, grid);
        }

        /* Separator between rows */
        if (y < CITY_SIZE - 1) {
            int sep_y = start_y + 3 + y * (cell_height + 1);
            wmove(monitor->win_map, sep_y, start_x);
            draw_ch(monitor->win_map, ACS_LTEE, grid);
            for (int x = 0; x < CITY_SIZE; x++) {
                draw_hrun(monitor->win_map, grid, cell_width);
                if (x < CITY_SIZE - 1) {
                    draw_ch(monitor->win_map, ACS_PLUS, grid);
                } else {
                    draw_ch(monitor->win_map, ACS_RTEE, grid);
                }
            }
        }
    }

    /* Bottom grid line */
    int bottom_y = start_y + 1 + (CITY_SIZE - 1) * (cell_height + 1) + cell_height;
    wmove(monitor->win_map, bottom_y, start_x);
    draw_ch(monitor->win_map, ACS_LLCORNER, grid);
    for (int x = 0; x < CITY_SIZE; x++) {
        draw_hrun(monitor->win_map, grid, cell_width);
        if (x < CITY_SIZE - 1) draw_ch(monitor->win_map, ACS_BTEE, grid);
    }
    draw_ch(monitor->win_map, ACS_LRCORNER, grid);

    /* Legend */
    int legend_y = bottom_y + 2;

    wattron(monitor->win_map, A_BOLD);
    mvwprintw(monitor->win_map, legend_y, start_x, "Legend:");
    wattroff(monitor->win_map, A_BOLD);

    legend_y++;
    wattron(monitor->win_map, COLOR_PAIR(COLOR_BUILDING_HALL) | A_BOLD);
    mvwprintw(monitor->win_map, legend_y, start_x, "[H]");
    wattroff(monitor->win_map, COLOR_PAIR(COLOR_BUILDING_HALL) | A_BOLD);
    wprintw(monitor->win_map, " Hall  ");

    wattron(monitor->win_map, COLOR_PAIR(COLOR_BUILDING_COMPANY) | A_BOLD);
    wprintw(monitor->win_map, "<C>");
    wattroff(monitor->win_map, COLOR_PAIR(COLOR_BUILDING_COMPANY) | A_BOLD);
    wprintw(monitor->win_map, " Company  ");

    wattron(monitor->win_map, COLOR_PAIR(COLOR_BUILDING_MARKET) | A_BOLD);
    wprintw(monitor->win_map, "{S}");
    wattroff(monitor->win_map, COLOR_PAIR(COLOR_BUILDING_MARKET) | A_BOLD);
    wprintw(monitor->win_map, " Supermarket  ");

    wattron(monitor->win_map, COLOR_PAIR(COLOR_BUILDING_HOME) | A_BOLD);
    wprintw(monitor->win_map, "(R)");
    wattroff(monitor->win_map, COLOR_PAIR(COLOR_BUILDING_HOME) | A_BOLD);
    wprintw(monitor->win_map, " Residential");

    if (monitor->config.show_mailbox) {
        legend_y++;
        wattron(monitor->win_map, COLOR_PAIR(COLOR_ALERT) | A_BOLD);
        mvwprintw(monitor->win_map, legend_y, start_x, "%c", grid ? ACS_DIAMOND : '*');
        wattroff(monitor->win_map, COLOR_PAIR(COLOR_ALERT) | A_BOLD);
        wprintw(monitor->win_map, " = Mailbox");
    }

    wrefresh(monitor->win_map);
}

/* 
 * DRAW INFORMATION 
 */

void spy_monitor_draw_info(spy_monitor_t *monitor) {
    if (!monitor || !monitor->win_info) return;

    werase(monitor->win_info);
    box(monitor->win_info, 0, 0);

    wattron(monitor->win_info, A_BOLD);
    mvwprintw(monitor->win_info, 0, 2, " Information ");
    wattroff(monitor->win_info, A_BOLD);

    int line = 2;

    if (monitor->selected_character >= 0) {
        character_info_t character;
        if (monitor->api->get_character_by_index(monitor->api->context,
                                                 monitor->selected_character,
                                                 &character) == 0) {
            int ccol = get_character_color(character.type);
            wattron(monitor->win_info, ccol | A_BOLD);
            mvwprintw(monitor->win_info, line++, 2, "%s [%s]",
                      character.name, get_character_symbol(character.type));
            wattroff(monitor->win_info, ccol | A_BOLD);

            mvwprintw(monitor->win_info, line++, 2, "Type: %s",
                      character_type_to_string(character.type));
            mvwprintw(monitor->win_info, line++, 2, "Position: (%d, %d)",
                      character.position.x, character.position.y);

            mvwprintw(monitor->win_info, line++, 2, "Health: %u/10 HP",
                      character.health_points);

            if (monitor->config.show_health_bars) {
                int bar_color = (character.health_points > 7) ? COLOR_INFO :
                                (character.health_points > 3) ? COLOR_WARNING : COLOR_ALERT;
                wattron(monitor->win_info, COLOR_PAIR(bar_color));
                mvwprintw(monitor->win_info, line, 2, "[");
                for (int i = 0; i < 10; i++) {
                    wprintw(monitor->win_info, i < character.health_points ? "=" : " ");
                }
                wprintw(monitor->win_info, "]");
                wattroff(monitor->win_info, COLOR_PAIR(bar_color));
                line++;
            }

            mvwprintw(monitor->win_info, line++, 2, "Activity: %s",
                      activity_to_string(character.activity));
            mvwprintw(monitor->win_info, line++, 2, "Home: (%d, %d)",
                      character.home.x, character.home.y);

            if (character.type == CHARACTER_CITIZEN) {
                mvwprintw(monitor->win_info, line++, 2, "Workplace: (%d, %d)",
                          character.workplace.x, character.workplace.y);
            }

            if (character.is_suspected) {
                wattron(monitor->win_info, COLOR_PAIR(COLOR_ALERT) | A_BOLD);
                mvwprintw(monitor->win_info, line++, 2, "*** SUSPECT ***");
                wattroff(monitor->win_info, COLOR_PAIR(COLOR_ALERT) | A_BOLD);
            }
        }
    } else {
        mvwprintw(monitor->win_info, line++, 2, "Select a character");
        mvwprintw(monitor->win_info, line++, 2, "using keys 0–9");
    }

    wrefresh(monitor->win_info);
}

/* 
 * DRAW STATISTICS
 */

void spy_monitor_draw_stats(spy_monitor_t *monitor) {
    if (!monitor || !monitor->win_stats) return;

    simulation_state_t state;
    if (monitor->api->get_simulation_state(monitor->api->context, &state) != 0) {
        return;
    }

    werase(monitor->win_stats);
    box(monitor->win_stats, 0, 0);

    wattron(monitor->win_stats, A_BOLD);
    mvwprintw(monitor->win_stats, 0, 2, " Statistics ");
    wattroff(monitor->win_stats, A_BOLD);

    int line = 1;
    mvwprintw(monitor->win_stats, line++, 2, "Successful thefts: %u",  state.stats.successful_thefts);
    mvwprintw(monitor->win_stats, line++, 2, "Failed thefts:     %u",  state.stats.failed_thefts);
    mvwprintw(monitor->win_stats, line++, 2, "Messages sent:     %u",  state.stats.messages_sent);
    mvwprintw(monitor->win_stats, line++, 2, "Messages intercepted: %u",state.stats.messages_intercepted);
    mvwprintw(monitor->win_stats, line++, 2, "Fights:            %u",  state.stats.combats);   /* ← fix: combats */
    mvwprintw(monitor->win_stats, line++, 2, "Casualties:        %u",  state.stats.casualties);
    mvwprintw(monitor->win_stats, line++, 2, "Detections:        %u",  state.stats.detections);

    wrefresh(monitor->win_stats);
}

/* 
 * DRAW LOGS
 */

void spy_monitor_draw_logs(spy_monitor_t *monitor) {
    if (!monitor || !monitor->win_logs) return;

    werase(monitor->win_logs);
    box(monitor->win_logs, 0, 0);

    wattron(monitor->win_logs, A_BOLD);
    mvwprintw(monitor->win_logs, 0, 2, " Event log ");
    wattroff(monitor->win_logs, A_BOLD);

    int max_y, max_x; getmaxyx(monitor->win_logs, max_y, max_x);
    int visible_lines = max_y - 3;
    if (visible_lines < 1) { 
        wrefresh(monitor->win_logs); 
        return; 
    }

    int log_count = monitor->api->get_log_count(monitor->api->context);

    if (monitor->config.auto_scroll_logs) {
        monitor->log_scroll_offset = (log_count > visible_lines) ? (log_count - visible_lines) : 0;
    }

    for (int i = 0; i < visible_lines && i + monitor->log_scroll_offset < log_count; i++) {
        log_entry_t entry;
        if (monitor->api->get_log_entry(monitor->api->context, i + monitor->log_scroll_offset, &entry) == 0) {
            int color;
            switch (entry.type) {
                case EVENT_ALERT:
                case EVENT_COMBAT:
                case EVENT_NETWORK_DISSOLVED: color = COLOR_PAIR(COLOR_ALERT);   break;
                case EVENT_WARNING:
                case EVENT_DETECTION:          color = COLOR_PAIR(COLOR_WARNING);break;
                default:                       color = COLOR_PAIR(COLOR_INFO);   break;
            }

            char truncated_msg[256];
            int max_msg_len = max_x - 12; /* "[0000] " + margins */
            if (max_msg_len < 10) {
                max_msg_len = 10;
            }
            if (max_msg_len > (int)sizeof(truncated_msg) - 1) {
                max_msg_len = (int)sizeof(truncated_msg) - 1;
            }
            /* safe copy */
            strncpy(truncated_msg, entry.message, (size_t)max_msg_len);
            truncated_msg[max_msg_len] = '\0';

            wattron(monitor->win_logs, color);
            mvwprintw(monitor->win_logs, i + 1, 2, "[%4u] %s", entry.turn, truncated_msg);
            wattroff(monitor->win_logs, color);
        }
    }

    if (log_count > visible_lines) {
        mvwprintw(monitor->win_logs, max_y - 1, max_x - 20, "[%d/%d]",
                  monitor->log_scroll_offset + visible_lines, log_count);
    }

    wrefresh(monitor->win_logs);
}

/* 
 * DRAW HELP
 */

void spy_monitor_draw_help(spy_monitor_t *monitor) {
    if (!monitor || !monitor->win_help) return;

    werase(monitor->win_help);

    wattron(monitor->win_help, A_BOLD);
    mvwprintw(monitor->win_help, 0, 2,
              "Q:Quit | P:Pause | G:Grid | M:Mailbox | ^v:Logs | 0-9:Select | H:Health");
    wattroff(monitor->win_help, A_BOLD);

    wrefresh(monitor->win_help);
}

/* 
 * INPUT HANDLING
 */

bool spy_monitor_handle_input(spy_monitor_t *monitor, int ch) {
    if (!monitor) return false;

    switch (ch) {
        case 'q': case 'Q': return false; /* Quit */

        case 'p': case 'P': monitor->paused = !monitor->paused; break;
        case 'g': case 'G': monitor->config.show_grid = !monitor->config.show_grid; break;
        case 'm': case 'M': monitor->config.show_mailbox = !monitor->config.show_mailbox; break;
        case 'h': case 'H': monitor->config.show_health_bars = !monitor->config.show_health_bars; break;

        case KEY_UP:
            if (monitor->log_scroll_offset > 0) {
                monitor->log_scroll_offset--;
                monitor->config.auto_scroll_logs = false;
            }
            break;

        case KEY_DOWN: {
            int log_count = monitor->api->get_log_count(monitor->api->context);
            int max_y, max_x; getmaxyx(monitor->win_logs, max_y, max_x);
            int visible_lines = max_y - 3;
            if (monitor->log_scroll_offset < log_count - visible_lines) {
                monitor->log_scroll_offset++;
            }
            if (monitor->log_scroll_offset >= log_count - visible_lines) {
                monitor->config.auto_scroll_logs = true;
            }
            break;
        }

        case '0': case '1': case '2': case '3': case '4':
        case '5': case '6': case '7': case '8': case '9': {
            int idx = ch - '0';
            int total = monitor->api->get_total_characters(monitor->api->context);
            if (idx < total) monitor->selected_character = idx;
            break;
        }
    }

    return true;
}

/* 
 * MAIN LOOP
 */

int spy_monitor_refresh(spy_monitor_t *monitor) {
    if (!monitor) return -1;
    spy_monitor_draw_status(monitor);
    spy_monitor_draw_map(monitor);
    spy_monitor_draw_info(monitor);
    spy_monitor_draw_stats(monitor);
    spy_monitor_draw_logs(monitor);
    spy_monitor_draw_help(monitor);
    return 0;
}

int spy_monitor_run(spy_monitor_t *monitor) {
    if (!monitor) return -1;

    timeout(monitor->config.refresh_rate_ms);

    while (monitor->is_running) {
        if (!monitor->paused) spy_monitor_refresh(monitor);

        int ch = getch();
        if (ch != ERR) {
            if (!spy_monitor_handle_input(monitor, ch)) break;
        }

        simulation_state_t state;
        if (monitor->api->get_simulation_state(monitor->api->context, &state) == 0) {
            if (!state.is_running || state.network_dissolved) {
                monitor->is_running = false;
            }
        }
    }

    return 0;
}

/* 
 * CONFIGURATION
 */

void spy_monitor_set_config(spy_monitor_t *monitor, const monitor_config_t *config) {
    if (monitor && config) {
        monitor->config = *config;
    }
}

void spy_monitor_get_config(spy_monitor_t *monitor, monitor_config_t *config) {
    if (monitor && config) {
        *config = monitor->config;
    }
}
