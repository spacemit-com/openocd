// SPDX-License-Identifier: GPL-2.0-or-later

/***************************************************************************
 *   Copyright (C) 2025 by liangzhen                                       *
 *   zhen.liang@spacemit.com                                               *
 ***************************************************************************/

#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <helper/log.h>
#include <helper/types.h>
#include "helper/command.h"
#include "helper/jim-nvp.h"
#include "coresight_trace.h"

#define CS_TIMESTAMP_CNTCR		0x000
#define CS_TIMESTAMP_CNTSR		0x004
#define CS_TIMESTAMP_CNTCVL		0x008
#define CS_TIMESTAMP_CNTCVU		0x00c

/* register description */
/* CS_TIMESTAMP_CNTCR - 0x000 */
#define CS_TIMESTAMP_CNTCR_EN		0x1
#define CS_TIMESTAMP_CNTCR_HDBG		0x2

/* CS_TIMESTAMP_CNTSR - 0x004 */
#define CS_TIMESTAMP_CNTSR_DBGH	0x2

struct cs_timestamp_private_config {
	bool halt_debug;
	uint64_t cntval;
};

static inline struct cs_timestamp_private_config
*cs_timestamp_private_config(struct cstrace_component *comp)
{
	assert(comp->private_config);
	return comp->private_config;
}

static struct cs_timestamp_private_config *alloc_default_cs_timestamp_private_config(void)
{
	struct cs_timestamp_private_config *config =  malloc(sizeof(struct cs_timestamp_private_config));
	if (!config) {
		LOG_ERROR("Out of memory!");
		return NULL;
	}

	config->halt_debug = false;

	return config;
}

#define CS_TIMESTAMP_CONFIG(F) struct cs_timestamp_private_config *(F) = cs_timestamp_private_config(comp)

static const struct {
	uint32_t offset;
	const char *label;
} timestamp_names[] = {
	{ CS_TIMESTAMP_CNTCR, "CNTCR" },
	{ CS_TIMESTAMP_CNTSR, "CNTSR" },
	{ CS_TIMESTAMP_CNTCVL, "CNTCVL" },
	{ CS_TIMESTAMP_CNTCVU, "CNTCVU" },
};

static int timestamp_find_reg_offset(const char *name)
{
	for (size_t i = 0; i < ARRAY_SIZE(timestamp_names); i++) {
		if (!strcasecmp(name, timestamp_names[i].label))
			return timestamp_names[i].offset;
	}

	LOG_ERROR("unknown coresight timestamp register %s", name);
	return -1;
}

static int timestamp_create(struct cstrace_component *comp)
{
	struct cs_timestamp_private_config *config = comp->private_config;
	if (!config) {
		config = alloc_default_cs_timestamp_private_config();
		if (!config)
			return ERROR_FAIL;
		comp->private_config = config;
	}
	return ERROR_OK;
}

static struct jim_nvp nvp_halt_debug_opts[] = {
	{ .name = "off", .value = false },
	{ .name = "on", .value = true },
	{ .name = NULL, .value = -1 }
};

enum timestamp_cfg_opts {
	CS_TIMESTAMP_CFG_HDBG,
	CS_TIMESTAMP_CFG_CNTVAL
};

static struct jim_nvp nvp_config_opts[] = {
	{ .name = "-halt-debug", .value = CS_TIMESTAMP_CFG_HDBG },
	{ .name = "-cntval", .value = CS_TIMESTAMP_CFG_CNTVAL },
	{ .name = NULL, .value = -1 }
};

static int timestamp_jim_configure(struct cstrace_component *comp, struct jim_getopt_info *goi)
{
	struct cs_timestamp_private_config *config = comp->private_config;
	if (!config) {
		config = alloc_default_cs_timestamp_private_config();
		if (!config)
			return JIM_ERR;
		comp->private_config = config;
	}

	if (!goi->argc)
		return JIM_OK;

	struct jim_nvp *n;
	int e = jim_nvp_name2value_obj(goi->interp, nvp_config_opts, goi->argv[0], &n);

	if (e != JIM_OK)
		return JIM_CONTINUE;

	e = jim_getopt_obj(goi, NULL);
	if (e != JIM_OK)
		return e;

	if (!goi->is_configure && goi->argc > 0) {
		/*no arguments */
		Jim_WrongNumArgs(goi->interp, 2, goi->argv - 2, "");
		return JIM_ERR;
	}

	switch (n->value) {
	case CS_TIMESTAMP_CFG_HDBG:
		if (goi->is_configure) {
			struct jim_nvp *halt_debug_nvp;
			e = jim_getopt_nvp(goi, nvp_halt_debug_opts, &halt_debug_nvp);
			if (e != JIM_OK) {
				jim_getopt_nvp_unknown(goi, nvp_halt_debug_opts, /*hadprefix*/ true);
				return e;
			}
			config->halt_debug = halt_debug_nvp->value;
		} else {
			Jim_SetResultString(goi->interp,
				jim_nvp_value2name_simple(nvp_halt_debug_opts, config->halt_debug)->name, -1);
		}
		break;
	case CS_TIMESTAMP_CFG_CNTVAL:
		if (goi->is_configure) {
			jim_wide w;
			e = jim_getopt_wide(goi, &w);
			if (e != JIM_OK)
				return e;
			config->cntval = (uint64_t)w;
		} else {
			Jim_SetResult(goi->interp, Jim_NewIntObj(goi->interp, config->cntval));
		}
		break;
	}
	return JIM_OK;
}

static int timestamp_enable(struct cstrace_component *comp)
{
	CS_TIMESTAMP_CONFIG(config);

	if (coresight_write_reg(comp, CS_TIMESTAMP_CNTCVL, config->cntval & 0xffffffff) != ERROR_OK)
		return ERROR_FAIL;

	if (coresight_write_reg(comp, CS_TIMESTAMP_CNTCVU, config->cntval >> 32) != ERROR_OK)
		return ERROR_FAIL;

	uint32_t cntcr = CS_TIMESTAMP_CNTCR_EN;
	cntcr = coresight_set_field(cntcr, CS_TIMESTAMP_CNTCR_HDBG, config->halt_debug);

	return coresight_write_reg(comp, CS_TIMESTAMP_CNTCR, cntcr);
}

static int timestamp_disable(struct cstrace_component *comp)
{
	uint32_t cntcr;
	if (coresight_read_reg(comp, CS_TIMESTAMP_CNTCR, &cntcr) != ERROR_OK)
		return ERROR_FAIL;

	cntcr = coresight_set_field(cntcr, CS_TIMESTAMP_CNTCR_EN, 0x0);

	return coresight_write_reg(comp, CS_TIMESTAMP_CNTCR, cntcr);
}

static int timestamp_status(struct cstrace_component *comp, struct command_invocation *cmd)
{
	uint32_t cntcr, cntsr, cntcvl, cntcvu;

	if (coresight_read_reg(comp, CS_TIMESTAMP_CNTCR, &cntcr) != ERROR_OK)
		return ERROR_FAIL;

	if (coresight_read_reg(comp, CS_TIMESTAMP_CNTSR, &cntsr) != ERROR_OK)
		return ERROR_FAIL;

	if (coresight_read_reg(comp, CS_TIMESTAMP_CNTCVL, &cntcvl) != ERROR_OK)
		return ERROR_FAIL;

	if (coresight_read_reg(comp, CS_TIMESTAMP_CNTCVU, &cntcvu) != ERROR_OK)
		return ERROR_FAIL;

	command_print(CMD, "Timestamp counter status: %s",
			coresight_get_field(cntcr, CS_TIMESTAMP_CNTCR_EN) ? "enabled" : "disabled");
	command_print(CMD, "Timestamp counter in debug mode: %s",
			jim_nvp_value2name_simple(nvp_halt_debug_opts, coresight_get_field(cntsr, CS_TIMESTAMP_CNTSR_DBGH))->name);
	command_print(CMD, "Timestamp counter value lower: 0x%x", cntcvl);
	command_print(CMD, "Timestamp counter value upper: 0x%x", cntcvu);

	return ERROR_OK;
}

static int timestamp_write(struct cstrace_component *comp, const char *reg_name, uint32_t value)
{
	int offset = timestamp_find_reg_offset(reg_name);
	if (offset < 0)
		return ERROR_FAIL;

	return coresight_write_reg(comp, offset, value);
}

static int timestamp_read(struct cstrace_component *comp, const char *reg_name, uint32_t *value)
{
	int offset = timestamp_find_reg_offset(reg_name);
	if (offset < 0)
		return ERROR_FAIL;

	return coresight_read_reg(comp, offset, value);
}

struct coresight_type coresight_timestamp = {
	.name = "timestamp",

	.coresight_create = timestamp_create,
	.coresight_jim_configure = timestamp_jim_configure,

	.enable = timestamp_enable,
	.disable = timestamp_disable,
	.status = timestamp_status,
	.write = timestamp_write,
	.read = timestamp_read,
};
