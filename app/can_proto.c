/*
 * can_proto.c
 * Pure functions, no HAL, so tests/test_proto.c can build them on the PC.
 */
#include "can_proto.h"

uint16_t proto_make_id(uint8_t type, uint8_t src, uint8_t dst)
{
    /* TODO: ID[10:8] type, ID[7:4] src, ID[3:0] dst */
    return 0;
}

void proto_pack(const can_msg_t *m, uint16_t *id, uint8_t payload[8])
{
    /* TODO */
}

int proto_unpack(uint16_t id, const uint8_t payload[8], can_msg_t *m)
{
    /* TODO: reject bad type / src values */
    return -1;
}
