/*
 * Copyright (C) 2021 <ace2nutzer @ xda>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */

#include <linux/module.h>
#include <linux/moduleparam.h>
#include <linux/a2n.h>

/*
 * Insomniac: the settings this flag guards are always open. Root is still
 * needed, because every guarded file is writable by root only.
 * The parameter stays, so tools that write to it keep working. The value
 * they write is accepted and changes nothing.
 */
bool a2n_allow = true;

static int set_a2n_allow(const char *buf, struct kernel_param *kp)
{
	return 0;
}
module_param_call(a2n_allow, set_a2n_allow, param_get_bool, &a2n_allow, 0644);

MODULE_AUTHOR("<ace2nutzer @ xda>");
MODULE_DESCRIPTION("A2N module");
MODULE_LICENSE("GPL v2");
