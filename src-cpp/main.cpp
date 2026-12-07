#include <csignal>
#include <cstdint>
#include <cstdlib>

#include "demo.h"
#include "newmod.h"
#include "util/log.h"
#include "ws.h"

int main(int argc, char **argv)
{
    // no argument leans on civetweb picking a free port, which start() logs once bound
    uint16_t port = 0;
    if (argc > 1)
    {
        const char *arg = argv[1];
        char *end = nullptr;
        const long requested = std::strtol(arg, &end, 10);

        // a launcher passing garbage needs a loud failure, not a silent default
        if (end == arg || *end != '\0' || requested < 0 || requested > 65535)
        {
            LOGF("usage: {} [port] (no port picks a free one)", argv[0]);
            return 1;
        }
        port = static_cast<uint16_t>(requested);
    }

    auto &server = ws_server_t::the();

    static ws_server_t *shutdown_target = &server; // signal handlers cannot capture

    // on proc end, run stop() to drain messages cleanly
    std::signal(SIGINT, [](int) { shutdown_target->stop(); });
    std::signal(SIGTERM, [](int) { shutdown_target->stop(); });

    // auto ticker = start_demo();
    newmod_t nm;

    server.start(port);

    LOGF("websocket server stopped");
    return 0;
}
