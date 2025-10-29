/* SPDX-License-Identifier: GPL-2.0-or-later */

/***************************************************************************
 *   Copyright (C) 2025 by liangzhen                                       *
 *   zhen.liang@spacemit.com                                               *
 ***************************************************************************/

#ifndef OPENOCD_TARGET_CORESIGHT_TRACE_H
#define OPENOCD_TARGET_CORESIGHT_TRACE_H

#include "arm_adi_v5.h"

#define CORESIGHT_ITCTRL	0xf00
#define CORESIGHT_CLAIMSET	0xfa0
#define CORESIGHT_CLAIMCLR	0xfa4
#define CORESIGHT_LAR		0xfb0
#define CORESIGHT_LSR		0xfb4
#define CORESIGHT_DEVARCH	0xfbc
#define CORESIGHT_AUTHSTATUS	0xfb8
#define CORESIGHT_DEVID		0xfc8
#define CORESIGHT_DEVTYPE	0xfcc

#define CORESIGHT_UNLOCK	0xc5acce55

#define CORESIGHT_TIMEOUT	10

enum cstrace_ap_type {
	CSTRACE_AP_TYPE_MEM_AP,
	CSTRACE_AP_TYPE_TARGET,
};

struct cstrace_ap {
	enum cstrace_ap_type type;
	void *ap;
};

struct cstrace_component {
	struct list_head lh;
	target_addr_t base;
	char *name;
	struct coresight_type *type;
	struct adiv5_mem_ap_spot spot;
	struct cstrace_ap *cstrace_ap;
	void *component_info;
	void *private_config;
};

struct coresight_type {
	const char *name;
	int (*coresight_create)(struct cstrace_component *comp);
	int (*coresight_jim_configure)(struct cstrace_component *comp, struct jim_getopt_info *goi);
	int (*coresight_jim_commands)(struct cstrace_component *comp, struct jim_getopt_info *goi);

	int (*enable)(struct cstrace_component *comp);
	int (*disable)(struct cstrace_component *comp);
	int (*status)(struct cstrace_component *comp, struct command_invocation *cmd);
	int (*write)(struct cstrace_component *comp, const char *reg_name, uint32_t value);
	int (*read)(struct cstrace_component *comp, const char *reg_name, uint32_t *value);

	const struct command_registration *commands;
};

static inline uint32_t coresight_get_field(uint32_t reg, uint32_t mask)
{
	return (reg & mask) / (mask & ~(mask << 1));
}

static inline uint32_t coresight_set_field(uint32_t reg, uint32_t mask, uint32_t val)
{
	return (reg & ~mask) | ((val * (mask & ~(mask << 1))) & mask);
}

int coresight_write_reg(const struct cstrace_component *comp, unsigned int reg, uint32_t value);
int coresight_read_reg(const struct cstrace_component *comp, unsigned int reg, uint32_t *value);
int coresight_read_buffer(const struct cstrace_component *comp, target_addr_t address,
		uint32_t size, uint8_t *buffer);

int coresight_lock(const struct cstrace_component *comp);
int coresight_unlock(const struct cstrace_component *comp);

int coresight_poll_register(const struct cstrace_component *comp, unsigned int reg,
		uint32_t mask, uint32_t value, int timeout);

int cstrace_cleanup_all(void);

int cstrace_register_commands(struct command_context *cmd_ctx);

extern struct coresight_type coresight_funnel;
extern struct coresight_type coresight_tmc;
extern struct coresight_type coresight_timestamp;

#endif /* OPENOCD_TARGET_CORESIGHT_TRACE_H */
