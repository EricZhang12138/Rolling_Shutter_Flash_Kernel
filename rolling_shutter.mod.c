#include <linux/module.h>
#define INCLUDE_VERMAGIC
#include <linux/build-salt.h>
#include <linux/elfnote-lto.h>
#include <linux/export-internal.h>
#include <linux/vermagic.h>
#include <linux/compiler.h>

BUILD_SALT;
BUILD_LTO_INFO;

MODULE_INFO(vermagic, VERMAGIC_STRING);
MODULE_INFO(name, KBUILD_MODNAME);

__visible struct module __this_module
__section(".gnu.linkonce.this_module") = {
	.name = KBUILD_MODNAME,
	.init = init_module,
#ifdef CONFIG_MODULE_UNLOAD
	.exit = cleanup_module,
#endif
	.arch = MODULE_ARCH_INIT,
};

#ifdef CONFIG_RETPOLINE
MODULE_INFO(retpoline, "Y");
#endif


static const struct modversion_info ____versions[]
__used __section("__versions") = {
	{ 0x788de109, "pwm_apply_state" },
	{ 0x8da6585d, "__stack_chk_fail" },
	{ 0x8c57fd86, "gpio_to_desc" },
	{ 0x41f5995d, "gpiod_set_raw_value" },
	{ 0xb1d1e178, "__platform_driver_register" },
	{ 0x5e49ac7a, "hrtimer_cancel" },
	{ 0xc1514a3b, "free_irq" },
	{ 0xfe990052, "gpio_free" },
	{ 0x92997ed8, "_printk" },
	{ 0x18dcce7b, "platform_driver_unregister" },
	{ 0x140623ad, "hrtimer_start_range_ns" },
	{ 0x4829a47e, "memcpy" },
	{ 0x704b9294, "devm_kmalloc" },
	{ 0x82f42d53, "devm_pwm_get" },
	{ 0x47229b5c, "gpio_request" },
	{ 0xc3c48799, "gpiod_direction_output_raw" },
	{ 0xbbf1bb1, "gpiod_direction_input" },
	{ 0x3b7d15ec, "hrtimer_init" },
	{ 0x3eb6440f, "gpiod_to_irq" },
	{ 0x92d5838e, "request_threaded_irq" },
	{ 0xeaaf4f90, "hrtimer_forward" },
	{ 0x6daa1b1, "param_ops_uint" },
	{ 0x8bd9818f, "param_ops_ulong" },
	{ 0xed2c1b79, "module_layout" },
};

MODULE_INFO(depends, "");

MODULE_ALIAS("of:N*T*Crs,led-control");
MODULE_ALIAS("of:N*T*Crs,led-controlC*");

MODULE_INFO(srcversion, "538A26B60448C337B66DC6C");
