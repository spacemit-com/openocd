// SPDX-License-Identifier: GPL-2.0-or-later

/***************************************************************************
 *   Copyright (C) 2025 by liangzhen                                       *
 *   zhen.liang@spacemit.com                                               *
 ***************************************************************************/

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <helper/log.h>
#include <helper/types.h>
#include <helper/list.h>
#include <helper/command.h>
#include <helper/nvp.h>
#include <helper/jim-nvp.h>
#include "target.h"
#include "coresight_trace.h"

static OOCD_LIST_HEAD(all_cstrace_component);

static struct coresight_type *coresight_type[] = {
	&coresight_funnel,
	&coresight_tmc,
	&coresight_timestamp,
};

int coresight_write_reg(const struct cstrace_component *comp, unsigned int reg, uint32_t value)
{
	if (comp->cstrace_ap->type == CSTRACE_AP_TYPE_TARGET)
		return target_write_phys_u32(comp->cstrace_ap->ap, comp->base + reg, value);

	return mem_ap_write_atomic_u32(comp->cstrace_ap->ap, comp->spot.base + reg, value);
}

int coresight_read_reg(const struct cstrace_component *comp, unsigned int reg, uint32_t *value)
{
	if (!value)
		return ERROR_COMMAND_ARGUMENT_INVALID;

	if (comp->cstrace_ap->type == CSTRACE_AP_TYPE_TARGET) {
		uint8_t value_buf[4];
		int retval = target_read_phys_memory(comp->cstrace_ap->ap, comp->base + reg, 4, 1, value_buf);
		if (retval == ERROR_OK)
			*value = target_buffer_get_u32(comp->cstrace_ap->ap, value_buf);
		else
			*value = 0x0;
		return retval;
	}

	return mem_ap_read_atomic_u32(comp->cstrace_ap->ap, comp->spot.base + reg, value);
}

int coresight_read_buffer(const struct cstrace_component *comp, target_addr_t address,
		uint32_t size, uint8_t *buffer)
{
	if (comp->cstrace_ap->type == CSTRACE_AP_TYPE_TARGET)
		return target_read_buffer(comp->cstrace_ap->ap, address, size, buffer);

	return mem_ap_read_buf(comp->cstrace_ap->ap, buffer, 4, size / 4, address);
}

int coresight_lock(const struct cstrace_component *comp)
{
	return coresight_write_reg(comp, CORESIGHT_LAR, 0x0);
}

int coresight_unlock(const struct cstrace_component *comp)
{
	return coresight_write_reg(comp, CORESIGHT_LAR, CORESIGHT_UNLOCK);
}

int coresight_poll_register(const struct cstrace_component *comp, unsigned int reg,
		uint32_t mask, uint32_t value, int timeout)
{
	assert(timeout > 0);

	int ret;
	uint32_t regval;

	do {
		ret = coresight_read_reg(comp, reg, &regval);
		if (ret != ERROR_OK)
			return ret;

		if (coresight_get_field(regval, mask) == value)
			break;

		alive_sleep(10);
	} while (--timeout);

	if (!timeout) {
		LOG_ERROR("%s poll 0x%x timeout", comp->name, reg);
		return ERROR_WAIT;
	}

	return ERROR_OK;
}

int cstrace_cleanup_all(void)
{
	struct cstrace_component *obj, *tmp;
	list_for_each_entry_safe(obj, tmp, &all_cstrace_component, lh) {
		free(obj->component_info);
		free(obj->private_config);
		free(obj->cstrace_ap);
		free(obj->name);
		free(obj->type);
		free(obj);
	}

	return ERROR_OK;
}

COMMAND_HANDLER(handle_cstrace_read)
{
	if (CMD_ARGC != 1)
		return ERROR_COMMAND_SYNTAX_ERROR;

	struct cstrace_component *comp = CMD_DATA;

	if (coresight_unlock(comp) != ERROR_OK)
		return ERROR_FAIL;

	uint32_t value;
	int retval = comp->type->read(comp, CMD_ARGV[0], &value);

	if (coresight_lock(comp) != ERROR_OK)
		return ERROR_FAIL;

	if (retval != ERROR_OK) {
		command_print(CMD, "failed to read register '%s'", CMD_ARGV[0]);
		return retval;
	}

	command_print(CMD, "0x%08" PRIx32, value);

	return retval;
}

COMMAND_HANDLER(handle_cstrace_write)
{
	if (CMD_ARGC != 2)
		return ERROR_COMMAND_SYNTAX_ERROR;

	struct cstrace_component *comp = CMD_DATA;

	uint32_t value;
	COMMAND_PARSE_NUMBER(u32, CMD_ARGV[1], value);

	if (coresight_unlock(comp) != ERROR_OK)
		return ERROR_FAIL;

	int retval = comp->type->write(comp, CMD_ARGV[0], value);

	if (coresight_lock(comp) != ERROR_OK)
		return ERROR_FAIL;

	if (retval != ERROR_OK)
		command_print(CMD, "failed to write '0x%x' to register '%s'", value, CMD_ARGV[0]);

	return retval;
}

COMMAND_HANDLER(handle_cstrace_status)
{
	if (CMD_ARGC != 0)
		return ERROR_COMMAND_SYNTAX_ERROR;

	struct cstrace_component *comp = CMD_DATA;

	if (coresight_unlock(comp) != ERROR_OK)
		return ERROR_FAIL;

	int retval = comp->type->status(comp, CMD);

	if (coresight_lock(comp) != ERROR_OK)
		return ERROR_FAIL;

	if (retval != ERROR_OK)
		command_print(CMD, "failed to get '%s' status", comp->name);

	return retval;
}

COMMAND_HANDLER(handle_cstrace_disable)
{
	if (CMD_ARGC != 0)
		return ERROR_COMMAND_SYNTAX_ERROR;

	struct cstrace_component *comp = CMD_DATA;

	if (coresight_unlock(comp) != ERROR_OK)
		return ERROR_FAIL;

	int retval = comp->type->disable(comp);

	if (coresight_lock(comp) != ERROR_OK)
		return ERROR_FAIL;

	if (retval != ERROR_OK)
		command_print(CMD, "failed to disable '%s'", comp->name);

	return retval;
}

COMMAND_HANDLER(handle_cstrace_enable)
{
	if (CMD_ARGC != 0)
		return ERROR_COMMAND_SYNTAX_ERROR;

	struct cstrace_component *comp = CMD_DATA;

	if (coresight_unlock(comp) != ERROR_OK)
		return ERROR_FAIL;

	int retval = comp->type->enable(comp);

	if (coresight_lock(comp) != ERROR_OK)
		return ERROR_FAIL;

	if (retval != ERROR_OK)
		command_print(CMD, "failed to enable '%s'", comp->name);

	return retval;
}

enum coresight_cfg_opts {
	CORESIGHT_CFG_TYPE,
	CORESIGHT_CFG_TARGET,
	CORESIGHT_CFG_BASE,
	CORESIGHT_CFG_INVALID = -1
};

static struct nvp nvp_config_opts[] = {
	{ .name = "-type", .value = CORESIGHT_CFG_TYPE },
	{ .name = "-target", .value = CORESIGHT_CFG_TARGET },
	{ .name = "-base", .value = CORESIGHT_CFG_BASE },
	{ .name = NULL, .value = CORESIGHT_CFG_INVALID },
};

static COMMAND_HELPER(cstrace_component_configure, struct cstrace_component *comp,
		unsigned int index, bool is_configure)
{
	const struct nvp *n;
	struct jim_getopt_info goi;
	const char *result;
	int reslen;
	int retval;
	while (index < CMD_ARGC) {
		if (comp->type->coresight_jim_configure) {
			jim_getopt_setup(&goi, CMD_CTX->interp, CMD_ARGC - index, CMD_JIMTCL_ARGV + index);
			goi.is_configure = is_configure;
			retval = (*comp->type->coresight_jim_configure)(comp, &goi);
			index = CMD_ARGC - goi.argc;

			result = Jim_GetString(Jim_GetResult(CMD_CTX->interp), &reslen);
			if (reslen > 0)
				command_print(CMD, "%s", result);

			if (retval == JIM_OK) {
				/* more? */
				continue;
			}
			if (retval == JIM_ERR) {
				/* An error */
				return ERROR_FAIL;
			}
			/* otherwise we 'continue' below */
		}

		jim_getopt_setup(&goi, CMD_CTX->interp, CMD_ARGC - index, CMD_JIMTCL_ARGV + index);
		goi.is_configure = is_configure;
		retval = adiv5_jim_mem_ap_spot_configure(&comp->spot, &goi);
		index = CMD_ARGC - goi.argc;

		result = Jim_GetString(Jim_GetResult(CMD_CTX->interp), &reslen);
		if (reslen > 0)
			command_print(CMD, "%s", result);

		if (retval == JIM_OK)
			continue;
		if (retval == JIM_ERR)
			return retval;

		n = nvp_name2value(nvp_config_opts, CMD_ARGV[index]);
		if (!n->name) {
			nvp_unknown_command_print(CMD, nvp_config_opts, NULL, CMD_ARGV[index]);
			return ERROR_COMMAND_ARGUMENT_INVALID;
		}
		index++;
		switch (n->value) {
		case CORESIGHT_CFG_TYPE:
			if (is_configure) {
				command_print(CMD, "not settable: %s", n->name);
				return ERROR_COMMAND_ARGUMENT_INVALID;
			}
			if (index != CMD_ARGC)
				return ERROR_COMMAND_SYNTAX_ERROR;
			command_print(CMD, "%s", comp->type->name);
			break;
		case CORESIGHT_CFG_TARGET:
			if (is_configure) {
				if (index == CMD_ARGC) {
					command_print(CMD, "missing argument to %s", CMD_ARGV[index - 1]);
					return ERROR_COMMAND_ARGUMENT_INVALID;
				}

				struct target *target = get_target(CMD_ARGV[index]);
				if (!target) {
					command_print(CMD, "Target '%s' could not be found", CMD_ARGV[index]);
					return ERROR_COMMAND_ARGUMENT_INVALID;
				}
				comp->cstrace_ap->type = CSTRACE_AP_TYPE_TARGET;
				comp->cstrace_ap->ap = target;
				index++;
			} else {
				if (index != CMD_ARGC)
					return ERROR_COMMAND_SYNTAX_ERROR;
				if (comp->cstrace_ap->type == CSTRACE_AP_TYPE_TARGET) {
					struct target *target = comp->cstrace_ap->ap;
					command_print(CMD, "%s", target_name(target));
				} else {
					command_print(CMD, "not target");
				}
			}
			break;
		case CORESIGHT_CFG_BASE:
			if (is_configure) {
				if (index == CMD_ARGC) {
					command_print(CMD, "missing argument to %s", CMD_ARGV[index - 1]);
					return ERROR_COMMAND_ARGUMENT_INVALID;
				}
				COMMAND_PARSE_ADDRESS(CMD_ARGV[index], comp->base);
				index++;
			} else {
				if (index != CMD_ARGC)
					return ERROR_COMMAND_SYNTAX_ERROR;
				command_print(CMD, TARGET_ADDR_FMT, comp->base);
			}
			break;
		}
	}

	return ERROR_OK;
}

COMMAND_HANDLER(handle_cstrace_configure)
{
	if (!CMD_ARGC)
		return ERROR_COMMAND_SYNTAX_ERROR;

	bool is_configure = !strcmp(CMD_NAME, "configure");

	struct cstrace_component *comp = CMD_DATA;

	return CALL_COMMAND_HANDLER(cstrace_component_configure, comp, 0, is_configure);
}

static const struct command_registration cstrace_instance_command_handlers[] = {
	{
		.name = "configure",
		.mode = COMMAND_ANY,
		.handler = handle_cstrace_configure,
		.help  = "configure a new coresight trace component for use",
		.usage = "[cstrace_component_attribute ...]",
	},
	{
		.name = "cget",
		.mode = COMMAND_ANY,
		.handler = handle_cstrace_configure,
		.help  = "returns the specified coresight trace component attribute",
		.usage = "cstrace_component_attribute",
	},
	{
		.name = "enable",
		.handler = handle_cstrace_enable,
		.mode  = COMMAND_EXEC,
		.help = "enable the coresight trace component",
		.usage = "",
	},
	{
		.name = "disable",
		.handler = handle_cstrace_disable,
		.mode  = COMMAND_EXEC,
		.help = "disable the coresight trace component",
		.usage = "",
	},
	{
		.name  = "status",
		.mode  = COMMAND_EXEC,
		.handler = handle_cstrace_status,
		.help  = "show coresight trace component status",
		.usage = "",
	},
	{
		.name = "write",
		.mode = COMMAND_EXEC,
		.handler = handle_cstrace_write,
		.help = "write to a coresight trace component register",
		.usage = "<register> <value>",
	},
	{
		.name = "read",
		.mode = COMMAND_EXEC,
		.handler = handle_cstrace_read,
		.help = "read a trace component register",
		.usage = "<register>",
	},
	COMMAND_REGISTRATION_DONE
};

COMMAND_HANDLER(handle_cstrace_create)
{
	int retval = ERROR_OK;

	if (CMD_ARGC < 2)
		return ERROR_COMMAND_SYNTAX_ERROR;

	/* check if the coresight trace component name clashes with an existing command name */
	Jim_Cmd *jimcmd = Jim_GetCommand(CMD_CTX->interp, CMD_JIMTCL_ARGV[0], JIM_NONE);
	if (jimcmd) {
		command_print(CMD, "Command: %s Exists", CMD_ARGV[0]);
		return ERROR_FAIL;
	}

	/* does coresight trace component type exist */
	const char *cp = CMD_ARGV[1];
	size_t x;
	for (x = 0; x < ARRAY_SIZE(coresight_type); x++) {
		if (strcmp(cp, coresight_type[x]->name) == 0) {
			/* found */
			break;
		}
	}
	if (x == ARRAY_SIZE(coresight_type)) {
		char *all = NULL;
		for (x = 0; x < ARRAY_SIZE(coresight_type); x++) {
			char *prev = all;
			if (all)
				all = alloc_printf("%s, %s", all, coresight_type[x]->name);
			else
				all = alloc_printf("%s", coresight_type[x]->name);
			free(prev);
			if (!all) {
				LOG_ERROR("Out of memory");
				return ERROR_FAIL;
			}
		}
		command_print(CMD, "Unknown coresight trace component type %s, try one of %s", cp, all);
		free(all);
		return ERROR_FAIL;
	}

	/* Create it */
	struct cstrace_component *comp = calloc(1, sizeof(struct cstrace_component));
	if (!comp) {
		LOG_ERROR("Out of memory");
		return ERROR_FAIL;
	}

	/* allocate memory for each unique coresight type */
	comp->type = malloc(sizeof(struct coresight_type));
	if (!comp->type) {
		LOG_ERROR("Out of memory");
		free(comp);
		return ERROR_FAIL;
	}

	memcpy(comp->type, coresight_type[x], sizeof(struct coresight_type));

	comp->name = strdup(CMD_ARGV[0]);
	if (!comp->name) {
		LOG_ERROR("Out of memory");
		free(comp->type);
		free(comp);
		return ERROR_FAIL;
	}

	adiv5_mem_ap_spot_init(&comp->spot);

	comp->cstrace_ap = calloc(1, sizeof(struct cstrace_ap));
	if (!comp->cstrace_ap) {
		LOG_ERROR("Out of memory");
		free(comp->name);
		free(comp->type);
		free(comp);
		return ERROR_FAIL;
	}

	/* Do the rest as "configure" options */
	bool is_configure = true;
	retval = CALL_COMMAND_HANDLER(cstrace_component_configure, comp, 2, is_configure);
	if (retval == ERROR_OK) {
		if (!comp->cstrace_ap->ap && !comp->spot.dap) {
			command_print(CMD, "-target or -dap required when creating coresight trace component");
			retval = ERROR_COMMAND_ARGUMENT_INVALID;
		}
	}

	if (retval != ERROR_OK) {
		free(comp->cstrace_ap);
		free(comp->name);
		free(comp->type);
		free(comp);
		return retval;
	}

	if (comp->type->coresight_create) {
		retval = (*comp->type->coresight_create)(comp);
		if (retval != ERROR_OK) {
			LOG_DEBUG("coresight_create failed");
			free(comp->private_config);
			free(comp->component_info);
			free(comp->cstrace_ap);
			free(comp->name);
			free(comp->type);
			free(comp);
			return retval;
		}
	}

	/* now - create the new coresight component name command */
	const struct command_registration cstrace_subcommands[] = {
		{
			.chain = cstrace_instance_command_handlers,
		},
		{
			.chain = comp->type->commands,
		},
		COMMAND_REGISTRATION_DONE
	};
	const struct command_registration cstrace_commands[] = {
		{
			.name = CMD_ARGV[0],
			.mode = COMMAND_ANY,
			.help = "coresight trace command group",
			.usage = "",
			.chain = cstrace_subcommands,
		},
		COMMAND_REGISTRATION_DONE
	};
	retval = register_commands_with_data(CMD_CTX, NULL, cstrace_commands, comp);
	if (retval != ERROR_OK) {
		free(comp->private_config);
		free(comp->component_info);
		free(comp->cstrace_ap);
		free(comp->name);
		free(comp->type);
		free(comp);
		return retval;
	}

	if (!comp->cstrace_ap->ap) {
		comp->cstrace_ap->ap = dap_get_ap(comp->spot.dap, comp->spot.ap_num);
		comp->cstrace_ap->type = CSTRACE_AP_TYPE_MEM_AP;
	}

	if (!comp->cstrace_ap->ap) {
		LOG_ERROR("coresight trace cannot get AP");
		free(comp->private_config);
		free(comp->component_info);
		free(comp->cstrace_ap);
		free(comp->name);
		free(comp->type);
		free(comp);
		return ERROR_FAIL;
	}

	list_add_tail(&comp->lh, &all_cstrace_component);

	return ERROR_OK;
}

COMMAND_HANDLER(handle_cstrace_types)
{
	if (CMD_ARGC != 0)
		return ERROR_COMMAND_SYNTAX_ERROR;

	for (size_t x = 0; x < ARRAY_SIZE(coresight_type); x++)
		command_print(CMD, "%s", coresight_type[x]->name);

	return ERROR_OK;
}

COMMAND_HANDLER(handle_cstrace_names)
{
	struct cstrace_component *entry;

	if (CMD_ARGC != 0)
		return ERROR_COMMAND_SYNTAX_ERROR;

	list_for_each_entry(entry, &all_cstrace_component, lh)
		command_print(CMD, "%s", entry->name);

	return ERROR_OK;
}

static const struct command_registration cstrace_subcommand_handlers[] = {
	{
		.name = "create",
		.mode = COMMAND_CONFIG,
		.handler = handle_cstrace_create,
		.usage = "name type [options ...]",
		.help = "Creates a new coresight trace component",
	},
	{
		.name = "types",
		.mode = COMMAND_ANY,
		.handler = handle_cstrace_types,
		.help = "Returns the available coresight trace component types as "
			"a list of strings",
		.usage = "",
	},
	{
		.name = "names",
		.mode = COMMAND_ANY,
		.handler = handle_cstrace_names,
		.help = "Returns the names of all coresight trace components as a "
			"list of strings",
		.usage = "",
	},
	COMMAND_REGISTRATION_DONE
};

static const struct command_registration cstrace_command_handlers[] = {
	{
		.name = "cstrace",
		.mode = COMMAND_CONFIG,
		.help = "configure coresight trace",
		.chain = cstrace_subcommand_handlers,
		.usage = "",
	},
	COMMAND_REGISTRATION_DONE
};

int cstrace_register_commands(struct command_context *cmd_ctx)
{
	return register_commands(cmd_ctx, NULL, cstrace_command_handlers);
}
