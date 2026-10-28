/*
 * test_proto.c
 * Host-side test for the frame layout and filter. Build: make -C tests
 * Expected IDs worked out by hand from the README layout:
 *   COMMAND(2) from master(0) to node 2      -> 0x202
 *   TELEMETRY(4) from node 3 to master(0)    -> 0x430
 *   SYNC(1) from master to broadcast(F)      -> 0x10F
 *   ESTOP(0) broadcast                        -> 0x00F  (lowest type = wins arbitration)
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
    can_msg_t a, b;
    uint16_t id;
    uint8_t p[8];

    CHECK(proto_make_id(MSG_COMMAND, 0, 2) == 0x202, "id_command");
    CHECK(proto_make_id(MSG_TELEMETRY, 3, 0) == 0x430, "id_telemetry");
    CHECK(proto_make_id(MSG_SYNC, 0, NODE_BROADCAST) == 0x10F, "id_sync");
    CHECK(proto_make_id(MSG_ESTOP, 0, NODE_BROADCAST) < proto_make_id(MSG_SYNC, 0, NODE_BROADCAST),
          "estop_beats_sync");
    CHECK(proto_make_id(MSG_HEARTBEAT, 0, 0xF) <= 0x7FF, "id_fits_11_bits");

    /* zero first: memcmp also compares struct padding */
    memset(&a, 0, sizeof(a));
    memset(&b, 0, sizeof(b));
    a.type = MSG_TELEMETRY; a.src = 2; a.dst = 0; a.code = TEL_STATUS; a.seq = 200;
    a.data = 0xDEADBEEF; a.flags = FLAG_SAFE | FLAG_WDG_RESET; a.state = NODE_SAFE;
    proto_pack(&a, &id, p);
    CHECK(id == 0x420, "pack_id");
    CHECK(p[2] == 0xEF && p[5] == 0xDE, "data_little_endian");
    CHECK(proto_unpack(id, p, &b) == 0 && memcmp(&a, &b, sizeof(a)) == 0, "round_trip");

    CHECK(proto_unpack(0x620, p, &b) != 0, "reject_bad_type");      /* type 6 */
    CHECK(proto_unpack(0x450, p, &b) != 0, "reject_bad_src");       /* src 5 */
    CHECK(proto_unpack(0x427, p, &b) != 0, "reject_bad_dst");       /* dst 7 */

    CHECK(proto_accepts(2, 0x202), "filter_to_me");
    CHECK(proto_accepts(2, 0x10F), "filter_broadcast");
    CHECK(!proto_accepts(2, 0x203), "filter_other_node");
    CHECK(proto_accepts(NODE_MASTER, 0x430), "filter_master_hears_all");

    if (errors == 0) printf("ALL TESTS PASSED\n");
    return errors != 0;
}
