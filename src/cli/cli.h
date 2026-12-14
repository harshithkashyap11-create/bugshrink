#ifndef BUGSHRINK_CLI_H
#define BUGSHRINK_CLI_H

#include "bugshrink/bugshrink.h"

typedef enum { CMD_REDUCE, CMD_VERIFY, CMD_COMPARE, CMD_BENCHMARK, CMD_INSPECT, CMD_RESUME } Command;

typedef struct {
    Config cfg;
    Command command;
    unsigned trials;
    bool show_help, quick, format_given, algorithm_given, tests_given, duration_given;
} Arguments;

Config default_config(void);
bool parse_args(Arguments *, int, char **);
bool config_check(const Config *);
bool protect_destinations(const Config *, bool, bool, bool);
void help(void);
int commands(int, char **);
int interactive_menu(void);
int comparison(const Config *, const Input *, const Algorithm *, size_t, Bytes *, const char *, unsigned);
int benchmark_command(const Arguments *);
int benchmark_target(const char *, const char *);

#endif
