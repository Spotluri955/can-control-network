/*
 * test_proto.c
 * Host-side test for pack/unpack. Build: make -C tests
 * Fill in the expected IDs by hand first.
 */
#include <stdio.h>
#include <string.h>
#include "../app/can_proto.h"

static int errors = 0;

#define CHECK(cond, name) do { \
    if (cond) printf("PASS %s\n", name); \
    else { printf("FAIL %s\n", name); errors++; } \
} while (0)

int main(void)
{
    /* TODO: proto_make_id(MSG_COMMAND, 0, 2) == 0x??? */
    /* TODO: round trip pack -> unpack gives the same struct */
    /* TODO: unpack rejects a type that doesn't exist */

    if (errors == 0) printf("ALL TESTS PASSED\n");
    return errors != 0;
}
