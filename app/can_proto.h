/*
 * can_proto.h
 * 11-bit ID + 8 byte payload layout. See README for the table.
 */
#ifndef CAN_PROTO_H
#define CAN_PROTO_H

#include <stdint.h>

#define NODE_MASTER     0x0
#define NODE_BROADCAST  0xF

enum msg_type {
    MSG_ESTOP     = 0,
    MSG_SYNC      = 1,
    MSG_COMMAND   = 2,
    MSG_ACK       = 3,
    MSG_TELEMETRY = 4,
    MSG_HEARTBEAT = 5,
};

#define FLAG_SAFE        (1u << 0)
#define FLAG_ERR_PASSIVE (1u << 1)
#define FLAG_BUSOFF_SEEN (1u << 2)

typedef struct {
    uint8_t  type;
    uint8_t  src;
    uint8_t  dst;
    uint8_t  code;
    uint8_t  seq;
    uint32_t data;
    uint8_t  flags;
} can_msg_t;

uint16_t proto_make_id(uint8_t type, uint8_t src, uint8_t dst);
void     proto_pack(const can_msg_t *m, uint16_t *id, uint8_t payload[8]);
int      proto_unpack(uint16_t id, const uint8_t payload[8], can_msg_t *m);  /* 0 = ok */

#endif
