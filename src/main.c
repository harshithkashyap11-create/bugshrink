#include "cli/cli.h"

static void cancel_run(int signal_number)
{
    (void)signal_number;
    cancelled = 1;
}

int main(int argc, char **argv)
{
    struct sigaction action = {0};
    action.sa_handler = cancel_run;
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGINT, &action, NULL) || sigaction(SIGTERM, &action, NULL)) {
        perror("sigaction");
        return 4;
    }
    return argc == 1 ? interactive_menu() : commands(argc, argv);
}
