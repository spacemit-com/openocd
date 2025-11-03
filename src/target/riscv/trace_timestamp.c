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

/* Control register */
#define RVTRACE_TIMESTAMP_CTRL			0x040
#define RVTRACE_TIMESTAMP_CTRL_ACTIVE		0x1
#define RVTRACE_TIMESTAMP_CTRL_COUNT		0x2
#define RVTRACE_TIMESTAMP_CTRL_RESET		0x4
#define RVTRACE_TIMESTAMP_CTRL_RUNINDEBUG	0x8
#define RVTRACE_TIMESTAMP_CTRL_MODE		0x70
#define RVTRACE_TIMESTAMP_CTRL_PRESCALE		0x300
#define RVTRACE_TIMESTAMP_CTRL_ENABLE		0x8000
#define RVTRACE_TIMESTAMP_CTRL_WIDTH		0x3f000000

#define RVTRACE_TIMESTAMP_CTRL_PRESCALE_MAX	3

/* Counter register */
#define RVTRACE_TIMESTAMP_COUNTER_LOW		0x048
#define RVTRACE_TIMESTAMP_COUNTER_HIGH		0x04c

static const struct {
	uint32_t offset;
	const char *label;
} timestamp_names[] = {
	{ RVTRACE_TIMESTAMP_CTRL, "CONTROL" },
	{ RVTRACE_TIMESTAMP_COUNTER_LOW, "COUNTERLOW" },
	{ RVTRACE_TIMESTAMP_COUNTER_HIGH, "COUNTERHIGH" },
};

static int timestamp_find_reg_offset(const char *name)
{
	for (size_t i = 0; i < ARRAY_SIZE(timestamp_names); i++) {
		if (!strcasecmp(name, timestamp_names[i].label))
			return timestamp_names[i].offset;
	}

	LOG_ERROR("unknown rvtrace timestamp register %s", name);
	return -1;
}

static struct jim_nvp nvp_run_debug_opts[] = {
	{ .name = "off", .value = false },
	{ .name = "on", .value = true },
	{ .name = NULL, .value = -1 }
};

static struct jim_nvp nvp_mode_opts[] = {
	{ .name = "none", .value = RV_TIMESTAMP_MODE_NONE },
	{ .name = "external", .value = RV_TIMESTAMP_MODE_EXTERNAL },
	{ .name = "system", .value = RV_TIMESTAMP_MODE_SYSTEM },
	{ .name = "core", .value = RV_TIMESTAMP_MODE_SYSTEM },
	{ .name = "shared", .value = RV_TIMESTAMP_MODE_SHARED },
	{ .name = "resv5", .value = RV_TIMESTAMP_MODE_RESV5 },
	{ .name = "resv6", .value = RV_TIMESTAMP_MODE_RESV6 },
	{ .name = "resv7", .value = RV_TIMESTAMP_MODE_RESV7 },
	{ .name = NULL, .value = -1 }
};

enum rv_timestamp_cfg_opts {
	RV_TIMESTAMP_CFG_RUN_DEBUG,
	RV_TIMESTAMP_CFG_MODE,
	RV_TIMESTAMP_CFG_PRESCALE
};

static struct jim_nvp nvp_config_opts[] = {
	{ .name = "-ts-run-debug", .value = RV_TIMESTAMP_CFG_RUN_DEBUG },
	{ .name = "-ts-mode", .value = RV_TIMESTAMP_CFG_MODE },
	{ .name = "-ts-prescale", .value = RV_TIMESTAMP_CFG_PRESCALE },
	{ .name = NULL, .value = -1 }
};

int rv_timestamp_jim_configure(struct rv_timestamp_config *config, struct jim_getopt_info *goi)
{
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
	case RV_TIMESTAMP_CFG_RUN_DEBUG:
		if (goi->is_configure) {
			struct jim_nvp *run_debug_nvp;
			e = jim_getopt_nvp(goi, nvp_run_debug_opts, &run_debug_nvp);
			if (e != JIM_OK) {
				jim_getopt_nvp_unknown(goi, nvp_run_debug_opts, /*hadprefix*/ true);
				return e;
			}
			config->run_debug = run_debug_nvp->value;
		} else {
			Jim_SetResultString(goi->interp,
				jim_nvp_value2name_simple(nvp_run_debug_opts, config->run_debug)->name, -1);
		}
		break;
	case RV_TIMESTAMP_CFG_MODE:
		if (goi->is_configure) {
			struct jim_nvp *mode_nvp;
			e = jim_getopt_nvp(goi, nvp_mode_opts, &mode_nvp);
			if (e != JIM_OK) {
				jim_getopt_nvp_unknown(goi, nvp_mode_opts, /*hadprefix*/ true);
				return e;
			}
			config->mode = mode_nvp->value;
		} else {
			Jim_SetResultString(goi->interp, jim_nvp_value2name_simple(nvp_mode_opts, config->mode)->name, -1);
		}
		break;
	case RV_TIMESTAMP_CFG_PRESCALE:
		if (goi->is_configure) {
			jim_wide w;
			e = jim_getopt_wide(goi, &w);
			if (e != JIM_OK)
				return e;
			if (w < 0 && w > RVTRACE_TIMESTAMP_CTRL_PRESCALE_MAX) {
				Jim_SetResultString(goi->interp, "Invalid timestamp prescale(>3)!", -1);
				return JIM_ERR;
			}
			config->prescale = (uint64_t)w;
		} else {
			Jim_SetResult(goi->interp, Jim_NewIntObj(goi->interp, config->prescale));
		}
		break;
	}

	return JIM_OK;
}

static int rvtrace_reset_timestamp(struct rvtrace_component *comp)
{
	if (rvtrace_write_reg(comp, RVTRACE_TIMESTAMP_CTRL, 0x0) != ERROR_OK)
		return ERROR_FAIL;

	if (rvtrace_poll_register(comp, RVTRACE_TIMESTAMP_CTRL, RVTRACE_TIMESTAMP_CTRL_ACTIVE, 0x0) != ERROR_OK)
		return ERROR_FAIL;

	if (rvtrace_write_reg(comp, RVTRACE_TIMESTAMP_CTRL, 0x1) != ERROR_OK)
		return ERROR_FAIL;

	return rvtrace_poll_register(comp, RVTRACE_TIMESTAMP_CTRL, RVTRACE_TIMESTAMP_CTRL_ACTIVE, 0x1);
}

int rvtrace_examine_timestamp(struct rvtrace_component *comp)
{
	int ret = ERROR_OK;

	uint32_t ctrl;
	if (rvtrace_read_reg(comp, RVTRACE_TIMESTAMP_CTRL, &ctrl) != ERROR_OK)
		return ERROR_FAIL;

	/* if separated reset for timestamp component is not implemented,
	 * a read-only copy of the corresponding trTeActive or trFunnelActive
	 * bit.
	 */
	if (!rvtrace_get_field(ctrl, RVTRACE_TIMESTAMP_CTRL_ACTIVE))
		ret = rvtrace_reset_timestamp(comp);

	if (ret != ERROR_OK)
		LOG_ERROR("%s: does not have a timestamp subcomponent", comp->name);

	return ret;
}

int rvtrace_enable_timestamp(struct rvtrace_component *comp, struct rv_timestamp_config *config)
{
	uint32_t ctrl, field_rb;
	ctrl = RVTRACE_TIMESTAMP_CTRL_ACTIVE | RVTRACE_TIMESTAMP_CTRL_COUNT |
			RVTRACE_TIMESTAMP_CTRL_ENABLE;
	ctrl = rvtrace_set_field(ctrl, RVTRACE_TIMESTAMP_CTRL_RUNINDEBUG, config->run_debug);
	ctrl = rvtrace_set_field(ctrl, RVTRACE_TIMESTAMP_CTRL_MODE, config->mode);
	ctrl = rvtrace_set_field(ctrl, RVTRACE_TIMESTAMP_CTRL_PRESCALE, config->prescale);

	if (rvtrace_write_reg(comp, RVTRACE_TIMESTAMP_CTRL, ctrl) != ERROR_OK)
		return ERROR_FAIL;

	/* read back ctrl register and check WARL bits */
	if (rvtrace_read_reg(comp, RVTRACE_TIMESTAMP_CTRL, &ctrl) != ERROR_OK)
		return ERROR_FAIL;

	field_rb = rvtrace_get_field(ctrl, RVTRACE_TIMESTAMP_CTRL_RUNINDEBUG);
	if (field_rb != config->run_debug)
		LOG_WARNING("%s: `-ts-run-debug` %s is not supported, revert to %s.", comp->name,
			jim_nvp_value2name_simple(nvp_run_debug_opts, config->run_debug)->name,
			jim_nvp_value2name_simple(nvp_run_debug_opts, field_rb)->name);

	field_rb = rvtrace_get_field(ctrl, RVTRACE_TIMESTAMP_CTRL_MODE);
	if (field_rb != config->mode)
		LOG_WARNING("%s: `-ts-mode` %s is not supported, revert to %s.", comp->name,
			jim_nvp_value2name_simple(nvp_mode_opts, config->mode)->name,
			jim_nvp_value2name_simple(nvp_mode_opts, field_rb)->name);

	field_rb = rvtrace_get_field(ctrl, RVTRACE_TIMESTAMP_CTRL_PRESCALE);
	if (field_rb != config->prescale)
		LOG_WARNING("%s: `-ts-prescale` %d is not supported, revert to %d.", comp->name,
			config->prescale, field_rb);

	return ERROR_OK;
}

int rvtrace_disable_timestamp(struct rvtrace_component *comp)
{
	uint32_t ctrl;
	if (rvtrace_read_reg(comp, RVTRACE_TIMESTAMP_CTRL, &ctrl) != ERROR_OK)
		return ERROR_FAIL;

	ctrl = rvtrace_set_field(ctrl, RVTRACE_TIMESTAMP_CTRL_ENABLE, 0x0);
	ctrl = rvtrace_set_field(ctrl, RVTRACE_TIMESTAMP_CTRL_COUNT, 0x0);

	return rvtrace_write_reg(comp, RVTRACE_TIMESTAMP_CTRL, ctrl);
}

static int timestamp_write(struct rvtrace_component *comp, const char *reg_name, uint32_t value)
{
	int offset = timestamp_find_reg_offset(reg_name);
	if (offset < 0)
		return ERROR_FAIL;

	return rvtrace_write_reg(comp, offset, value);
}

static int timestamp_read(struct rvtrace_component *comp, const char *reg_name, uint32_t *value)
{
	int offset = timestamp_find_reg_offset(reg_name);
	if (offset < 0)
		return ERROR_FAIL;

	return rvtrace_read_reg(comp, offset, value);
}

COMMAND_HANDLER(handle_timestamp_reset)
{
	if (CMD_ARGC != 0)
		return ERROR_COMMAND_SYNTAX_ERROR;

	struct rvtrace_component *comp = CMD_DATA;

	return rvtrace_reset_timestamp(comp);
}

COMMAND_HANDLER(handle_timestamp_status)
{
	if (CMD_ARGC != 0)
		return ERROR_COMMAND_SYNTAX_ERROR;

	struct rvtrace_component *comp = CMD_DATA;

	uint32_t ctrl;
	if (rvtrace_read_reg(comp, RVTRACE_TIMESTAMP_CTRL, &ctrl) != ERROR_OK)
		return ERROR_FAIL;

	command_print(cmd, "Control: %s",
			rvtrace_get_field(ctrl, RVTRACE_TIMESTAMP_CTRL_ENABLE) ? "enabled" : "disabled");
	command_print(cmd, "Mode: %s", jim_nvp_value2name_simple(nvp_mode_opts,
					rvtrace_get_field(ctrl, RVTRACE_TIMESTAMP_CTRL_MODE))->name);
	command_print(cmd, "Width: 0x%x", rvtrace_get_field(ctrl, RVTRACE_TIMESTAMP_CTRL_WIDTH));

	return ERROR_OK;
}

COMMAND_HANDLER(handle_timestamp_write)
{
	if (CMD_ARGC != 2)
		return ERROR_COMMAND_SYNTAX_ERROR;

	struct rvtrace_component *comp = CMD_DATA;

	uint32_t value;
	COMMAND_PARSE_NUMBER(u32, CMD_ARGV[1], value);

	int retval = timestamp_write(comp, CMD_ARGV[0], value);
	if (retval != ERROR_OK) {
		command_print(CMD, "failed to write '0x%x' to register '%s'", value, CMD_ARGV[0]);
		return retval;
	}

	return retval;
}

COMMAND_HANDLER(handle_timestamp_read)
{
	if (CMD_ARGC != 1)
		return ERROR_COMMAND_SYNTAX_ERROR;

	struct rvtrace_component *comp = CMD_DATA;

	uint32_t value;
	int retval = timestamp_read(comp, CMD_ARGV[0], &value);
	if (retval != ERROR_OK) {
		command_print(CMD, "failed to read register '%s'", CMD_ARGV[0]);
		return retval;
	}

	command_print(CMD, "0x%08" PRIx32, value);

	return retval;
}

static const struct command_registration timestamp_exec_command_handlers[] = {
	{
		.name = "reset",
		.mode  = COMMAND_EXEC,
		.handler = handle_timestamp_reset,
		.help  = "reset timestamp",
		.usage = "",
	},
	{
		.name  = "status",
		.mode  = COMMAND_EXEC,
		.handler = handle_timestamp_status,
		.help  = "show riscv timestamp subcomponent status",
		.usage = "",
	},
	{
		.name  = "write",
		.mode  = COMMAND_EXEC,
		.handler = handle_timestamp_write,
		.help  = "write to a riscv timestamp subcomponent register",
		.usage = "<register> <value>",
	},
	{
		.name = "read",
		.mode = COMMAND_EXEC,
		.handler = handle_timestamp_read,
		.help = "read a riscv timestamp subcomponent register",
		.usage = "<register>",
	},
	COMMAND_REGISTRATION_DONE
};

const struct command_registration rv_timestamp_command_handlers[] = {
	{
		.name = "timestamp",
		.mode = COMMAND_ANY,
		.help = "Timestamp command group",
		.usage = "",
		.chain = timestamp_exec_command_handlers
	},
	COMMAND_REGISTRATION_DONE
};
