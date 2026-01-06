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
#include <helper/command.h>
#include <helper/jim-nvp.h>
#include "riscv_trace.h"

#define RVTRACE_ATBBRIDGE_CTRL			0x000
#define RVTRACE_ATBBRIDGE_IMPL			0x004

/* register description */
/* trAtbBridgeControl */
#define RVTRACE_ATBBRIDGE_CTRL_ACTIVE		0x1
#define RVTRACE_ATBBRIDGE_CTRL_ENABLE		0x2
#define RVTRACE_ATBBRIDGE_CTRL_EMPTY		0x8
#define RVTRACE_ATBBRIDGE_CTRL_ID		0x7f00

#define RVTRACE_ATBBRIDGE_CTRL_ID_MAX		0x6f

struct rv_atbbridge_info {
	bool was_enabled;
};

struct rv_atbbridge_private_config {
	uint32_t id;
};

static inline struct rv_atbbridge_info *rv_atbbridge_info(struct rvtrace_component *comp)
{
	assert(comp->component_info);
	return comp->component_info;
}

static inline struct rv_atbbridge_private_config *rv_atbbridge_private_config(struct rvtrace_component *comp)
{
	assert(comp->private_config);
	return comp->private_config;
}

#define RV_ATBBRIDGE_INFO(R) struct rv_atbbridge_info *(R) = rv_atbbridge_info(comp)

static struct rv_atbbridge_private_config *alloc_default_rv_atbbridge_private_config(void)
{
	struct rv_atbbridge_private_config *config =  malloc(sizeof(struct rv_atbbridge_private_config));
	if (!config) {
		LOG_ERROR("Out of memory!");
		return NULL;
	}

	/* 0 is reserved by the ATB specification and should not be used. */
	config->id = 1;

	return config;
}

static const struct {
	uint32_t offset;
	const char *label;
} atbbridge_names[] = {
	{ RVTRACE_ATBBRIDGE_CTRL, "CONTROL" },
	{ RVTRACE_ATBBRIDGE_IMPL, "IMPL" },
};

static int atbbridge_find_reg_offset(const char *name)
{
	for (size_t i = 0; i < ARRAY_SIZE(atbbridge_names); i++) {
		if (!strcasecmp(name, atbbridge_names[i].label))
			return atbbridge_names[i].offset;
	}

	LOG_ERROR("unknown rvtrace atbbridge register %s", name);
	return -1;
}

static int atbbridge_create(struct rvtrace_component *comp)
{
	struct rv_atbbridge_private_config *config = comp->private_config;
	if (!config) {
		config = alloc_default_rv_atbbridge_private_config();
		if (!config)
			return ERROR_FAIL;
		comp->private_config = config;
	}
	comp->component_info = calloc(1, sizeof(struct rv_atbbridge_info));
	if (!comp->component_info) {
		LOG_ERROR("Failed to allocate atbbridge info structure.");
		return ERROR_FAIL;
	}
	return ERROR_OK;
}
enum rv_atbbridge_cfg_opts {
	CS_ATBBRIDGE_CFG_ID,
};

static struct jim_nvp nvp_config_opts[] = {
	{ .name = "-id", .value = CS_ATBBRIDGE_CFG_ID },
	{ .name = NULL, .value = -1 }
};

static int atbbridge_jim_configure(struct rvtrace_component *comp, struct jim_getopt_info *goi)
{
	struct rv_atbbridge_private_config *config = comp->private_config;
	if (!config) {
		config = alloc_default_rv_atbbridge_private_config();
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
	case CS_ATBBRIDGE_CFG_ID:
		if (goi->is_configure) {
			jim_wide w;
			e = jim_getopt_wide(goi, &w);
			if (e != JIM_OK)
				return e;
			if (w < 1 && w > RVTRACE_ATBBRIDGE_CTRL_ID_MAX) {
				Jim_SetResultString(goi->interp, "Invalid ID!", -1);
				return JIM_ERR;
			}
			config->id = (uint32_t)w;
		} else {
			Jim_SetResult(goi->interp, Jim_NewIntObj(goi->interp, config->id));
		}
		break;
	}
	return JIM_OK;
}
static int atbbridge_enable(struct rvtrace_component *comp)
{
	RV_ATBBRIDGE_INFO(info);

	if (info->was_enabled)
		return ERROR_OK;

	struct rv_atbbridge_private_config *config = rv_atbbridge_private_config(comp);

	uint32_t ctrl = rvtrace_set_field(RVTRACE_ATBBRIDGE_CTRL_ACTIVE, RVTRACE_ATBBRIDGE_CTRL_ID, config->id);
	if (rvtrace_write_reg(comp, RVTRACE_ATBBRIDGE_CTRL, ctrl) != ERROR_OK)
		return ERROR_FAIL;

	if (rvtrace_enable_component(comp) != ERROR_OK)
		return ERROR_FAIL;

	info->was_enabled = true;

	return ERROR_OK;
}

static int atbbridge_disable(struct rvtrace_component *comp)
{
	RV_ATBBRIDGE_INFO(info);

	if (!info->was_enabled)
		return ERROR_OK;

	if (rvtrace_disable_component(comp) != ERROR_OK)
		return ERROR_FAIL;

	/*
	 * this is a hw bug for k3
	 *
	 * if (rvtrace_poll_register(comp, RVTRACE_ATBBRIDGE_CTRL, RVTRACE_ATBBRIDGE_CTRL_EMPTY, 1) != ERROR_OK)
	 * 	return ERROR_FAIL;
	 */

	info->was_enabled = false;

	return ERROR_OK;
}

static int atbbridge_status(struct rvtrace_component *comp, struct command_invocation *cmd)
{
	uint32_t ctrl;

	if (rvtrace_read_reg(comp, RVTRACE_ATBBRIDGE_CTRL, &ctrl) != ERROR_OK)
		return ERROR_FAIL;

	command_print(cmd, "Control: %s",
			rvtrace_get_field(ctrl, RVTRACE_ATBBRIDGE_CTRL_ENABLE) ? "enabled" : "disabled");
	command_print(cmd, "Empty: %d", rvtrace_get_field(ctrl, RVTRACE_ATBBRIDGE_CTRL_EMPTY));
	command_print(cmd, "ID: 0x%x", rvtrace_get_field(ctrl, RVTRACE_ATBBRIDGE_CTRL_ID));

	return ERROR_OK;
}

static int atbbridge_write(struct rvtrace_component *comp, const char *reg_name, uint32_t value)
{
	int offset = atbbridge_find_reg_offset(reg_name);
	if (offset < 0)
		return ERROR_FAIL;

	return rvtrace_write_reg(comp, offset, value);
}

static int atbbridge_read(struct rvtrace_component *comp, const char *reg_name, uint32_t *value)
{
	int offset = atbbridge_find_reg_offset(reg_name);
	if (offset < 0)
		return ERROR_FAIL;

	return rvtrace_read_reg(comp, offset, value);
}

struct rvtrace_type rvtrace_atbbridge = {
	.name = "atbbridge",
	.id_type = RVTRACE_COMPONENT_TYPE_ATBBRIDGE,
	.version = rvtrace_component_mkversion(1, 0),

	.rvtrace_create = atbbridge_create,
	.rvtrace_jim_configure = atbbridge_jim_configure,

	.enable = atbbridge_enable,
	.disable = atbbridge_disable,
	.status = atbbridge_status,
	.write = atbbridge_write,
	.read = atbbridge_read,
};
