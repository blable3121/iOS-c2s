/*
 * Broadcom's BCM4375, a Wi-Fi chip that does its own scanning, joining and ciphering: what board/bcm4375.c (the chip, its
 * firmware and the rings messages go through) offers to board/bcm_sta.c (what is asked of it).
 *
 *   bcm4375_command()      a numbered request of the firmware's; the answer comes back into the same buffer
 *   bcm4375_get(), _set()  the same for its named settings
 *   bcm4375_send()         one Ethernet frame to the network joined
 *
 * Each returns 0 or an errno (the firmware's own reason is in the log and in bcm4375_refusal()). Requests are made one at a
 * time, from threads that may sleep. What the firmware says by itself comes to bcm_sta_event() and bcm_sta_frame(), on the
 * driver's thread: they make no requests.
 */
#ifndef HAKIOS_BCM4375_H
#define HAKIOS_BCM4375_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* the numbered requests used here */
#define WLC_UP                  2
#define WLC_DOWN                3
#define WLC_SET_INFRA           20
#define WLC_SET_AUTH            22
#define WLC_GET_RATE            12
#define WLC_GET_BSSID           23
#define WLC_SET_SSID            26
#define WLC_SET_KEY             45
#define WLC_DISASSOC            52
#define WLC_SET_PM              86
#define WLC_GET_RSSI            127
#define WLC_SET_WSEC            134
#define WLC_GET_PHY_NOISE       135
#define WLC_GET_BSS_INFO        136
#define WLC_SET_WPA_AUTH        165
#define WLC_GET_VAR             262
#define WLC_SET_VAR             263
#define ASK_HEAR                0x613   /* (ours: tools/bcm4375/listen.c) */
#define ASK_SEND                0x614
#define ASK_OTHER               0x615
#define AWDL_CHANSPEC           0xd02c  /* channel 44 of 5 GHz, 20 MHz wide */

int      bcm4375_command(uint32_t command, void *buffer, size_t length);
int      bcm4375_get(const char *name, void *value, size_t length);
int      bcm4375_other(bool set, const char *name, void *value, size_t length);  /* the same of the chip's other radio (awdl=N) */
int      bcm4375_set(const char *name, const void *value, size_t length);
int      bcm4375_set_number(const char *name, uint32_t value);
int      bcm4375_refusal(void);
uint32_t bcm4375_starts(void);                           /* how often it was started: after another one it has forgotten all of it */

/* the ring frames are sent through: made for the access point joined, gone with it */
int      bcm4375_flow_open(const uint8_t access_point[6], const uint8_t own[6]);
void     bcm4375_flow_close(void);
bool     bcm4375_send(void *mbuf, const void *frame, size_t length);     /* a chain of mbufs, or (NULL) the bytes */
void     bcm4375_send_wait(unsigned ms);                 /* until what was given to send is sent, or so long */

/* ---- bcm_sta.c's ---- */
struct bcm_event {
	uint32_t type, status, reason, auth;
	uint16_t flags;
	const uint8_t *address;                 /* six bytes */
	const uint8_t *data;
	size_t length;
};
void     bcm_sta_start(bool trial);             /* the firmware answers: on a thread of its own; `trial`: say what it can and scan once */
void     bcm_sta_again(void);                    /* the chip was silent and has been started again: it has forgotten all of it */
void     bcm_sta_event(const struct bcm_event *event);
void     bcm_sta_frame(const uint8_t *frame, size_t length);

/* What our part of the chip's program (tools/bcm4375/listen.c, awdl=N) puts before a frame it heard. */
#define BCM_HEARD 0x4e53494cu
struct bcm_heard {
	uint32_t magic;
	uint8_t begins, channel;        /* where the frame begins, from here */
	int8_t strength, noise;         /* dBm */
	uint32_t low, high;             /* the radio's clock, in us */
	uint16_t chanspec, length;
	uint32_t status, unused[2];
};

/* board/bcm_awdl.c */
void     bcm_awdl_start(void);
void     bcm_awdl_heard(const struct bcm_heard *h, const uint8_t *frame, size_t length);

#endif /* HAKIOS_BCM4375_H */
