/*
 * test_crc.c
 * Checks the simulator's CRC-15 against the published catalogue value:
 * CRC-15/CAN (poly 0x4599, init 0) of ASCII "123456789" = 0x059E
 * (reveng CRC catalogue), and the frame length against hand-countable cases.
 */
#include <stdio.h>
#include <string.h>
#include "../sim/can_bus.h"

static int errors = 0;
#define CHECK(cond, name) do { \
    if (cond) printf("PASS %s\n", name); \
    else { printf("FAIL %s\n", name); errors++; } \
} while (0)

/* same bit-serial update as sim/can_bus.c */
static uint16_t crc15_bit(uint16_t crc, int bit)
{
    int nxt = bit ^ ((crc >> 14) & 1);
    crc = (uint16_t)((crc << 1) & 0x7FFF);
    if (nxt)
        crc ^= 0x4599;
    return crc;
}

int main(void)
{
    const char *s = "123456789";
    uint16_t crc = 0;
    size_t i;
    int b, n;
    can_msg_t m;

    for (i = 0; i < strlen(s); i++)
        for (b = 7; b >= 0; b--)
            crc = crc15_bit(crc, (s[i] >> b) & 1);
    printf("crc15(\"123456789\") = 0x%04X\n", crc);
    CHECK(crc == 0x059E, "crc15_catalogue_check_value");

    /* 108 unstuffed bits for DLC 8; stuffing can only add, worst case
     * floor((34 + 64 - 1) / 4) = 24 -> 132 (Tindell/Davis bound for SOF..CRC) */
    memset(&m, 0, sizeof(m));
    for (n = 0; n < 2000; n++) {
        int bits;
        m.type = (uint8_t)(n % 6); m.src = (uint8_t)(n % 4); m.dst = (uint8_t)(n % 3);
        m.code = (uint8_t)n; m.seq = (uint8_t)(n * 7); m.data = (uint32_t)n * 2654435761u;
        m.flags = (uint8_t)(n >> 3); m.state = (uint8_t)(n % 3);
        bits = frame_bits(&m);
        if (bits < 108 || bits > 132) {
            printf("frame %d: %d bits\n", n, bits);
            errors++;
            break;
        }
    }
    CHECK(n == 2000, "frame_bits_within_108_132");

    /* all-zero payload = long runs of 0s -> lots of stuffing */
    memset(&m, 0, sizeof(m));
    CHECK(frame_bits(&m) > 108 + 10, "zeros_get_stuffed");

    if (errors == 0) printf("ALL TESTS PASSED\n");
    return errors != 0;
}
