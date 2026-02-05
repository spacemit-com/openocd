/* SPDX-License-Identifier: GPL-2.0-or-later */

/***************************************************************************
 *   Copyright (C) 2025 by liangzhen                                       *
 *   zhen.liang@spacemit.com                                               *
 ***************************************************************************/

#ifndef OPENOCD_TARGET_RISCV_RISCV_TRACE_H
#define OPENOCD_TARGET_RISCV_RISCV_TRACE_H

#include <target/arm_adi_v5.h>

/* Control register common across all RISC-V trace components */
#define RVTRACE_COMPONENT_CTRL		    0x000
#define RVTRACE_COMPONENT_CTRL_ACTIVE	    0x1
#define RVTRACE_COMPONENT_CTRL_ENABLE	    0x2

/* Implementation register common across all RISC-V trace components */
#define RVTRACE_COMPONENT_IMPL		    0x004
#define RVTRACE_COMPONENT_IMPL_VERMAJOR	    0xf
#define RVTRACE_COMPONENT_IMPL_VERMINOR	    0xf0
#define RVTRACE_COMPONENT_IMPL_TYPE	    0xf00

#define DEFAULT_RVTRACE_TIMEOUT_SEC   10

/* Possible component types defined by the RISC-V Trace Control Interface */
enum rvtrace_component_type {
	RVTRACE_COMPONENT_TYPE_RESV0,
	RVTRACE_COMPONENT_TYPE_ENCODER, /* 0x1 */
	RVTRACE_COMPONENT_TYPE_RESV2,
	RVTRACE_COMPONENT_TYPE_RESV3,
	RVTRACE_COMPONENT_TYPE_RESV4,
	RVTRACE_COMPONENT_TYPE_RESV5,
	RVTRACE_COMPONENT_TYPE_RESV6,
	RVTRACE_COMPONENT_TYPE_RESV7,
	RVTRACE_COMPONENT_TYPE_FUNNEL, /* 0x8 */
	RVTRACE_COMPONENT_TYPE_RAMSINK, /* 0x9 */
	RVTRACE_COMPONENT_TYPE_PIBSINK, /* 0xA */
	RVTRACE_COMPONENT_TYPE_RESV11,
	RVTRACE_COMPONENT_TYPE_RESV12,
	RVTRACE_COMPONENT_TYPE_RESV13,
	RVTRACE_COMPONENT_TYPE_ATBBRIDGE, /* 0xE */
	RISCV_TRACE_COMPONENT_TYPE_RESV15
};

enum rvtrace_ap_type {
	RVTRACE_AP_TYPE_MEM_AP,
	RVTRACE_AP_TYPE_TARGET,
};

struct rvtrace_ap {
	enum rvtrace_ap_type type;
	void *ap;
};

struct rvtrace_component {
	struct list_head lh;
	target_addr_t base;
	char *name;
	struct rvtrace_type *type;
	struct adiv5_mem_ap_spot spot;
	struct rvtrace_ap *rvtrace_ap;
	void *component_info;
	void *private_config;
	bool reset_examine;
};

struct rvtrace_type {
	const char *name;
	enum rvtrace_component_type id_type;
	uint32_t version;
	int (*rvtrace_create)(struct rvtrace_component *comp);
	int (*rvtrace_jim_configure)(struct rvtrace_component *comp, struct jim_getopt_info *goi);
	int (*rvtrace_jim_commands)(struct rvtrace_component *comp, struct jim_getopt_info *goi);

	int (*examine)(struct rvtrace_component *comp);

	int (*enable)(struct rvtrace_component *comp);
	int (*disable)(struct rvtrace_component *comp);
	int (*status)(struct rvtrace_component *comp, struct command_invocation *cmd);
	int (*write)(struct rvtrace_component *comp, const char *reg_name, uint32_t value);
	int (*read)(struct rvtrace_component *comp, const char *reg_name, uint32_t *value);

	const struct command_registration *commands;
};

enum rv_timestamp_mode {
	RV_TIMESTAMP_MODE_NONE,
	RV_TIMESTAMP_MODE_EXTERNAL,
	RV_TIMESTAMP_MODE_SYSTEM,
	RV_TIMESTAMP_MODE_CORE,
	RV_TIMESTAMP_MODE_SHARED,
	RV_TIMESTAMP_MODE_RESV5,
	RV_TIMESTAMP_MODE_RESV6,
	RV_TIMESTAMP_MODE_RESV7,
};

struct rv_timestamp_config {
	bool run_debug;
	enum rv_timestamp_mode mode;
	uint32_t prescale;
};

#define rvtrace_component_mkversion(major, minor) ((((major) & 0xf) << 4) | ((minor) & 0xf))

static inline uint32_t rvtrace_get_field(uint32_t reg, uint32_t mask)
{
	return (reg & mask) / (mask & ~(mask << 1));
}

static inline uint32_t rvtrace_set_field(uint32_t reg, uint32_t mask, uint32_t val)
{
	return (reg & ~mask) | ((val * (mask & ~(mask << 1))) & mask);
}

int rvtrace_write_reg(const struct rvtrace_component *comp, unsigned int reg, uint32_t value);
int rvtrace_read_reg(const struct rvtrace_component *comp, unsigned int reg, uint32_t *value);
int rvtrace_read_buffer(const struct rvtrace_component *comp, target_addr_t address, uint32_t size, uint8_t *buffer);

int rvtrace_poll_register(struct rvtrace_component *comp, unsigned int reg, uint32_t mask, uint32_t value);

int rvtrace_enable_component(struct rvtrace_component *comp);
int rvtrace_disable_component(struct rvtrace_component *comp);

int rvtrace_cleanup_all(void);

int rvtrace_register_commands(struct command_context *cmd_ctx);

int rv_timestamp_jim_configure(struct rv_timestamp_config *config, struct jim_getopt_info *goi);
int rvtrace_examine_timestamp(struct rvtrace_component *comp);
int rvtrace_enable_timestamp(struct rvtrace_component *comp, struct rv_timestamp_config *config);
int rvtrace_disable_timestamp(struct rvtrace_component *comp);
extern const struct command_registration rv_timestamp_command_handlers[];

extern struct rvtrace_type rvtrace_encoder;
extern struct rvtrace_type rvtrace_funnel;
extern struct rvtrace_type rvtrace_atbbridge;

#endif /* OPENOCD_TARGET_RISCV_RISCV_TRACE_H */
