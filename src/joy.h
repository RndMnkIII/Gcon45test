#ifndef JOY_H
#define JOY_H

#include <stdint.h>

#define JOY_MAX_BYTES 9

typedef struct {
    uint8_t  rx[JOY_MAX_BYTES];  /* bytes recibidos tal cual */
    int      len;                /* cuantos bytes se llegaron a transferir */
    int      acks;               /* pulsos /ACK vistos */
    uint32_t ack_max_us;         /* mayor espera hasta /ACK */
} joy_t;

void joy_init(void);
void joy_poll(int port, joy_t *r);   /* port: 0 o 1 */

#endif
