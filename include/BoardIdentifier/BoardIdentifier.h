#ifndef BOARD_IDENTIFIER_H
#define BOARD_IDENTIFIER_H

#include <cstring>
#include <cstdlib>
#include <cstdint>

class BoardIdentifier
{
    public:
        static const char* getBoardIdentifier();
    private:
        static const char* fromHex(const uint32_t* hexValues);
};

#endif // BOARD_IDENTIFIER_H
