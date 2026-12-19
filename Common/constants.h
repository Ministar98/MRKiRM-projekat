#ifndef CONSTANTS_H
#define CONSTANTS_H

#include <QtGlobal>

namespace Constants
{
    constexpr quint16 SERVER_PORT = 27015;

    constexpr int HEADER_SIZE = 5;
    constexpr int MAX_PAYLOAD_SIZE = 4096;
    constexpr int BLOCK_SIZE = 4096;

    constexpr int MAX_CONNECTIONS = 16;
    constexpr int MAX_FILE_ID_LENGTH = 64;

    constexpr int DEFAULT_RATE_LIMIT = 100 * 1024;

    constexpr int CONNECTION_TIMEOUT_MS = 5000;
    constexpr int TRANSFER_TIMEOUT_MS = 90000;

    constexpr int SERVER_REQUEST_TIMEOUT_MS = 5000;
    constexpr int MAX_ACTIVE_CONNECTIONS = 64;

    constexpr int SERVER_TRANSFER_TIMEOUT_MS = 30000;
    constexpr int SERVER_CLOSING_TIMEOUT_MS = 5000;
    constexpr int CLIENT_CLOSING_TIMEOUT_MS = 5000;
}

#endif // CONSTANTS_H