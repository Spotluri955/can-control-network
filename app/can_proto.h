/*
 * can_proto.h
 * 11-bit standard ID + 8 byte payload.
 *
 *   ID[10:8]  message type (lower number wins arbitration)
 *   ID[7:4]   source node
 *   ID[3:0]   destination node (0xF = broadcast)
 *
 *   byte 0    code (command / telemetry / ack code)
 *   byte 1    sequence number (per sender, per type) -> dup / drop detection
 *   byte 2-5  data, little-endian
 *   byte 6    flags (FLAG_*)
 *   byte 7    sender state (NODE_INIT / NODE_RUN / NODE_SAFE)
 *
 * No extra checksum: CAN already puts a 15-bit CRC on every frame and the
 * controller drops frames that fail it.
 */
#ifndef CAN_PROTO_H
#define CAN_PROTO_H

#include <stdint.h>

#define NODE_MASTER     0x0
#define NODE_BROADCAST  0xF
#define MAX_NODE_ID     3       /* master + 3 nodes */

enum msg_type {
    MSG_ESTOP     = 0,
    MSG_SYNC      = 1,
    MSG_COMMAND   = 2,
    MSG_ACK       = 3,
    MSG_TELEMETRY = 4,
    MSG_HEARTBEAT = 5,
    MSG_TYPE_COUNT
};

/* command codes (MSG_COMMAND byte 0) */
enum cmd_code {
    CMD_PING       = 1,
    CMD_SET_OUTPUT = 2,     /* data = output value (0-100 % duty) */
    CMD_RESUME     = 3,     /* leave the e-stop latch */
    CMD_HANG       = 4,     /* debug: stop kicking the watchdog */
};

/* ack results (MSG_ACK data) */
enum ack_result {
    ACK_OK       = 0,
    ACK_REJECTED = 1,       /* node is not in RUN */
    ACK_UNKNOWN  = 2,
};

/* telemetry codes (MSG_TELEMETRY byte 0) */
#define TEL_STATUS 1

#define FLAG_SAFE        (1u << 0)
#define FLAG_ERR_PASSIVE (1u << 1)
#define FLAG_BUSOFF_SEEN (1u << 2)   /* has been bus-off since boot */
#define FLAG_WDG_RESET   (1u << 3)   /* last reset came from the watchdog */
#define FLAG_ESTOP       (1u << 4)

typedef enum { NODE_INIT = 0, NODE_RUN = 1, NODE_SAFE = 2 } node_state_t;

typedef struct {
    uint8_t  type;
    uint8_t  src;
    uint8_t  dst;
    uint8_t  code;
    uint8_t  seq;
    uint32_t data;
    uint8_t  flags;
    uint8_t  state;
} can_msg_t;

uint16_t proto_make_id(uint8_t type, uint8_t src, uint8_t dst);
void     proto_pack(const can_msg_t *m, uint16_t *id, uint8_t payload[8]);
int      proto_unpack(uint16_t id, const uint8_t payload[8], can_msg_t *m);  /* 0 = ok */
int      proto_accepts(uint8_t my_id, uint16_t id);                         /* filter */

#endif
