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

#define RVTRACE_FUNNEL_CTRL			0x000
#define RVTRACE_FUNNEL_IMPL			0x004
#define RVTRACE_FUNNEL_DISINPUT			0x008

/* register description */
/* trFunnelControl */
#define RVTRACE_FUNNEL_CTRL_ACTIVE		0x1
#define RVTRACE_FUNNEL_CTRL_ENABLE		0x2
#define RVTRACE_FUNNEL_CTRL_EMPTY		0x8
/* trFunnelDisInput */
#define RVTRACE_FUNNEL_DISINPUT_DISINPUT	0xffff

#define RVTRACE_FUNNEL_DISINPUT_MAX		15

struct rv_funnel_info {
	bool was_enabled;
	uint32_t disinput_lenb;
	bool ts_examined;
};

struct rv_funnel_private_config {
	uint32_t ports;
	bool ts_ctrl;
	struct rv_timestamp_config timestamp_config;
};

static inline struct rv_funnel_info *rv_funnel_info(struct rvtrace_component *comp)
{
	assert(comp->component_info);
	return comp->component_info;
}

static inline struct rv_funnel_private_config *rv_funnel_private_config(struct rvtrace_component *comp)
{
	assert(comp->private_config);
	return comp->private_config;
}

#define RV_FUNNEL_INFO(R) struct rv_funnel_info *(R) = rv_funnel_info(comp)

static struct rv_funnel_private_config *alloc_default_rv_funnel_private_config(void)
{
	struct rv_funnel_private_config *config =  malloc(sizeof(struct rv_funnel_private_config));
	if (!config) {
		LOG_ERROR("Out of memory!");
		return NULL;
	}

	config->ports = RVTRACE_FUNNEL_DISINPUT_DISINPUT;
	config->ts_ctrl = false;
	memset(&config->timestamp_config, 0, sizeof(struct rv_timestamp_config));

	return config;
}

static const struct {
	uint32_t offset;
	const char *label;
} funnel_names[] = {
	{ RVTRACE_FUNNEL_CTRL, "CONTROL" },
	{ RVTRACE_FUNNEL_IMPL, "IMPL" },
	{ RVTRACE_FUNNEL_DISINPUT, "DISINPUT" },
};

static int funnel_find_reg_offset(const char *name)
{
	for (size_t i = 0; i < ARRAY_SIZE(funnel_names); i++) {
		if (!strcasecmp(name, funnel_names[i].label))
			return funnel_names[i].offset;
	}

	LOG_ERROR("unknown rvtrace funnel register %s", name);
	return -1;
}

static int funnel_create(struct rvtrace_component *comp)
{
	struct rv_funnel_private_config *config = comp->private_config;
	if (!config) {
		config = alloc_default_rv_funnel_private_config();
		if (!config)
			return ERROR_FAIL;
		comp->private_config = config;
	}
	comp->component_info = calloc(1, sizeof(struct rv_funnel_info));
	if (!comp->component_info) {
		LOG_ERROR("Failed to allocate funnel info structure.");
		return ERROR_FAIL;
	}

	return ERROR_OK;
}

static struct jim_nvp nvp_timestamp_opts[] = {
	{ .name = "off", .value = false },
	{ .name = "on", .value = true },
	{ .name = NULL, .value = -1 }
};

enum rv_funnel_cfg_opts {
	RV_FUNNEL_CFG_PORTS,
	RV_FUNNEL_CFG_TIMESTAMP
};

static struct jim_nvp nvp_config_opts[] = {
	{ .name = "-ports", .value = RV_FUNNEL_CFG_PORTS },
	{ .name = "-timestamp", .value = RV_FUNNEL_CFG_TIMESTAMP },
	{ .name = NULL, .value = -1 }
};

static int funnel_jim_configure(struct rvtrace_component *comp, struct jim_getopt_info *goi)
{
	int e;
	struct rv_funnel_private_config *config = comp->private_config;
	if (!config) {
		config = alloc_default_rv_funnel_private_config();
		if (!config)
			return JIM_ERR;
		comp->private_config = config;
	}
	struct rv_timestamp_config *timestamp_config = &config->timestamp_config;

	if (!goi->argc)
		return JIM_OK;

	if (config->ts_ctrl) {
		e = rv_timestamp_jim_configure(timestamp_config, goi);
		if (e == JIM_OK) {
			/* more? */
			return JIM_OK;
		}
		if (e == JIM_ERR) {
			/* An error */
			return JIM_ERR;
		}
	}

	struct jim_nvp *n;
	e = jim_nvp_name2value_obj(goi->interp, nvp_config_opts, goi->argv[0], &n);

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
	case RV_FUNNEL_CFG_PORTS:
		if (goi->is_configure) {
			jim_wide w;
			e = jim_getopt_wide(goi, &w);
			if (e != JIM_OK)
				return e;
			if (w < 1 && w > RVTRACE_FUNNEL_DISINPUT_DISINPUT) {
				Jim_SetResultString(goi->interp, "Invalid ports!", -1);
				return JIM_ERR;
			}
			config->ports = (uint32_t)w;
		} else {
			Jim_SetResult(goi->interp, Jim_NewIntObj(goi->interp, config->ports));
		}
		break;
	case RV_FUNNEL_CFG_TIMESTAMP:
		if (goi->is_configure) {
			struct jim_nvp *timestamp_nvp;
			e = jim_getopt_nvp(goi, nvp_timestamp_opts, &timestamp_nvp);
			if (e != JIM_OK) {
				jim_getopt_nvp_unknown(goi, nvp_timestamp_opts, /*hadprefix*/ true);
				return e;
			}
			config->ts_ctrl = timestamp_nvp->value;
		} else {
			Jim_SetResultString(goi->interp, jim_nvp_value2name_simple(nvp_timestamp_opts, config->ts_ctrl)->name, -1);
		}
		break;
	}
	return JIM_OK;
}

static int funnel_examine(struct rvtrace_component *comp)
{
	RV_FUNNEL_INFO(info);

	uint32_t disinput_lenb = 0;
	/* set 0xffff to detect which inputs may be disabled in that trace funnel. */
	uint32_t disinput = RVTRACE_FUNNEL_DISINPUT_DISINPUT;

	if (rvtrace_write_reg(comp, RVTRACE_FUNNEL_DISINPUT, disinput) != ERROR_OK)
		return ERROR_FAIL;

	if (rvtrace_read_reg(comp, RVTRACE_FUNNEL_DISINPUT, &disinput) != ERROR_OK)
		return ERROR_FAIL;

	disinput = rvtrace_get_field(disinput, RVTRACE_FUNNEL_DISINPUT_DISINPUT);
	while (disinput) {
		disinput_lenb += disinput & 1;
		disinput >>= 1;
	}

	info->disinput_lenb = disinput_lenb;

	if (!info->disinput_lenb)
		LOG_INFO("[%s] all inputs are always enabled", comp->name);

	return ERROR_OK;
}

static int funnel_enable(struct rvtrace_component *comp)
{
	RV_FUNNEL_INFO(info);
	if (info->was_enabled)
		return ERROR_OK;

	struct rv_funnel_private_config *config = rv_funnel_private_config(comp);

	uint32_t disinput = rvtrace_set_field(0, RVTRACE_FUNNEL_DISINPUT_DISINPUT, ~config->ports);
	if (rvtrace_write_reg(comp, RVTRACE_FUNNEL_DISINPUT, disinput) != ERROR_OK)
		return ERROR_FAIL;

	if (rvtrace_enable_component(comp) != ERROR_OK)
		return ERROR_FAIL;

	info->was_enabled = true;

	if (config->ts_ctrl) {
		if (!info->ts_examined && rvtrace_examine_timestamp(comp) == ERROR_OK)
			info->ts_examined = true;
		if (info->ts_examined && rvtrace_enable_timestamp(comp, &config->timestamp_config) != ERROR_OK)
			LOG_ERROR("%s: fail to enable timestamp", comp->name);
	}

	return ERROR_OK;
}

static int funnel_disable(struct rvtrace_component *comp)
{
	RV_FUNNEL_INFO(info);

	if (!info->was_enabled)
		return ERROR_OK;

	if (rvtrace_disable_component(comp) != ERROR_OK)
		return ERROR_FAIL;

	if (rvtrace_poll_register(comp, RVTRACE_FUNNEL_CTRL, RVTRACE_FUNNEL_CTRL_EMPTY, 1) != ERROR_OK)
		return ERROR_FAIL;

	info->was_enabled = false;

	struct rv_funnel_private_config *config = rv_funnel_private_config(comp);
	if (config->ts_ctrl) {
		if (info->ts_examined && rvtrace_disable_timestamp(comp) != ERROR_OK)
			LOG_ERROR("%s: fail to disable timestamp", comp->name);
	}

	return ERROR_OK;
}

static int funnel_status(struct rvtrace_component *comp, struct command_invocation *cmd)
{
	uint32_t ctrl, disinput;

	if (rvtrace_read_reg(comp, RVTRACE_FUNNEL_CTRL, &ctrl) != ERROR_OK)
		return ERROR_FAIL;

	if (rvtrace_read_reg(comp, RVTRACE_FUNNEL_DISINPUT, &disinput) != ERROR_OK)
		return ERROR_FAIL;

	command_print(cmd, "Control: %s",
			rvtrace_get_field(ctrl, RVTRACE_FUNNEL_CTRL_ENABLE) ? "enabled" : "disabled");
	command_print(cmd, "Empty: %d", rvtrace_get_field(ctrl, RVTRACE_FUNNEL_CTRL_EMPTY));
	command_print(cmd, "Disinput: 0x%x", rvtrace_get_field(disinput, RVTRACE_FUNNEL_DISINPUT_DISINPUT));

	return ERROR_OK;
}

static int funnel_write(struct rvtrace_component *comp, const char *reg_name, uint32_t value)
{
	int offset = funnel_find_reg_offset(reg_name);
	if (offset < 0)
		return ERROR_FAIL;

	return rvtrace_write_reg(comp, offset, value);
}

static int funnel_read(struct rvtrace_component *comp, const char *reg_name, uint32_t *value)
{
	int offset = funnel_find_reg_offset(reg_name);
	if (offset < 0)
		return ERROR_FAIL;

	return rvtrace_read_reg(comp, offset, value);
}

static const struct command_registration funnel_command_handlers[] = {
	{
		.chain = rv_timestamp_command_handlers,
	},
	COMMAND_REGISTRATION_DONE
};

struct rvtrace_type rvtrace_funnel = {
	.name = "funnel",
	.id_type = RVTRACE_COMPONENT_TYPE_FUNNEL,
	.version = rvtrace_component_mkversion(1, 0),

	.rvtrace_create = funnel_create,
	.rvtrace_jim_configure = funnel_jim_configure,

	.examine = funnel_examine,

	.enable = funnel_enable,
	.disable = funnel_disable,
	.status = funnel_status,
	.write = funnel_write,
	.read = funnel_read,

	.commands = funnel_command_handlers,
};
