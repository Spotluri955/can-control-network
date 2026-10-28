/*
 * can_proto.c
 * Pure functions, no HAL, so tests/ and sim/ build them on the PC.
 */
#include "can_proto.h"

uint16_t proto_make_id(uint8_t type, uint8_t src, uint8_t dst)
{
    return (uint16_t)(((type & 0x7u) << 8) | ((src & 0xFu) << 4) | (dst & 0xFu));
}

void proto_pack(const can_msg_t *m, uint16_t *id, uint8_t payload[8])
{
    *id = proto_make_id(m->type, m->src, m->dst);
    payload[0] = m->code;
    payload[1] = m->seq;
    payload[2] = (uint8_t)(m->data);
    payload[3] = (uint8_t)(m->data >> 8);
    payload[4] = (uint8_t)(m->data >> 16);
    payload[5] = (uint8_t)(m->data >> 24);
    payload[6] = m->flags;
    payload[7] = m->state;
}

int proto_unpack(uint16_t id, const uint8_t payload[8], can_msg_t *m)
{
    uint8_t type = (id >> 8) & 0x7;
    uint8_t src = (id >> 4) & 0xF;
    uint8_t dst = id & 0xF;

    if (id > 0x7FF || type >= MSG_TYPE_COUNT || src > MAX_NODE_ID)
        return -1;
    if (dst > MAX_NODE_ID && dst != NODE_BROADCAST)
        return -1;

    m->type = type;
    m->src = src;
    m->dst = dst;
    m->code = payload[0];
    m->seq = payload[1];
    m->data = (uint32_t)payload[2] | ((uint32_t)payload[3] << 8) |
              ((uint32_t)payload[4] << 16) | ((uint32_t)payload[5] << 24);
    m->flags = payload[6];
    m->state = payload[7];
    return 0;
}

/* Same rule the hardware filter implements: the master hears everything,
 * nodes hear frames addressed to them or broadcast. */
int proto_accepts(uint8_t my_id, uint16_t id)
{
    uint8_t dst = id & 0xF;
    if (my_id == NODE_MASTER)
        return 1;
    return dst == my_id || dst == NODE_BROADCAST;
}
