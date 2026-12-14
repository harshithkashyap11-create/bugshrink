#include "bugshrink/bugshrink.h"

#include <stdlib.h>
#include <string.h>
#include <unistd.h>

const char *console_color(FILE *stream, const Config *config, ConsoleTone tone)
{
    static const char *truecolor[] = {"\033[0m", "\033[38;2;195;88;23m", "\033[38;2;197;206;133m", "\033[38;2;117;102;196m"};
    static const char *ansi[] = {"\033[0m", "\033[33m", "\033[32m", "\033[35m"};
    const char *terminal = getenv("TERM"), *depth = getenv("COLORTERM");
    if (config->no_color || getenv("NO_COLOR") || !isatty(fileno(stream)) ||
        (terminal && !strcmp(terminal, "dumb"))) return "";
    return depth && (!strcmp(depth, "truecolor") || !strcmp(depth, "24bit")) ? truecolor[tone] : ansi[tone];
}
