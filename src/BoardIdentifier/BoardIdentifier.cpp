#include "BoardIdentifier/BoardIdentifier.h"

const char* BoardIdentifier::getBoardIdentifier()
{
    volatile uint32_t val1 = *(volatile uint32_t *)0x0080A00C;
    volatile uint32_t val2 = *(volatile uint32_t *)0x0080A040;
    volatile uint32_t val3 = *(volatile uint32_t *)0x0080A044;
    volatile uint32_t val4 = *(volatile uint32_t *)0x0080A048;

    uint32_t registers[] = {val1, val2, val3, val4};

    return fromHex(registers);
}

const char* BoardIdentifier::fromHex(const uint32_t* hexValues)
{
    static char result[256];
    const char hexChars[] = "0123456789ABCDEF";
    size_t j = 0;

    for (size_t i = 0; i < 4; ++i)
    {
        uint32_t value = hexValues[i];
        for (int shift = 24; shift >= 0; shift -= 8)
        {
            uint8_t byte = (value >> shift) & 0xFF;
            result[j++] = hexChars[(byte >> 4) & 0x0F];
            result[j++] = hexChars[byte & 0x0F];
        }
    }
    result[j] = '\0';
    return result;
}
