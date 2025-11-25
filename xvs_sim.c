#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/gpio.h>
#include <linux/hrtimer.h>
#include <linux/ktime.h>



MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("XVS Signal Simulator (30Hz Square Wave)");

static uint SIM_GPIO = 140;
module_param(SIM_GPIO, uint, 0444);
MODULE_PARM_DESC(SIM_GPIO, "GPIO to output simulated XVS signal");

// Frequency 
static uint FPS = 30;
module_param(FPS, uint, 0444);

static struct hrtimer sim_timer;
static ktime_t interval;
static bool level = 0;

enum hrtimer_restart sim_timer_callback(struct hrtimer *timer){
    u64 now = ktime_get_ns();
    level = !level;
    gpio_set_value(SIM_GPIO, level);

    hrtimer_forward_now(timer, interval); // schedule the next timer's expiration time. Essential for periodic timers
    trace_printk("XVS_Fire_Time: %llu\n ", now);

    return HRTIMER_RESTART;
}


static int __init sim_init(void){
    int result;
    unsigned long ns_period;
    printk(KERN_INFO "XVS Sim: Starting %u Hz SIGNAL ON gpio %u\n", FPS, SIM_GPIO);

    if (!gpio_is_valid(SIM_GPIO)){
        printk(KERN_ERR "XVS Sim: Invalid GPIO\n");
        return -ENODEV;
    }

    result = gpio_request(SIM_GPIO, "xvs_simulator");
    if (result){
        printk(KERN_ERR "XVS Sim: Failed to request GPIO %u\n", SIM_GPIO);
        return result;
    }

    //set as output 
    gpio_direction_output(SIM_GPIO, 0);

    ns_period = 1000000000UL / (FPS * 2);
    interval = ktime_set(0, ns_period);

    hrtimer_init(&sim_timer, CLOCK_MONOTONIC, HRTIMER_MODE_REL);
    sim_timer.function = &sim_timer_callback;
    hrtimer_start(&sim_timer, interval, HRTIMER_MODE_REL);

    return 0;
}


static void __exit sim_exit(void){
    hrtimer_cancel(&sim_timer);
    gpio_set_value(SIM_GPIO, 0);
    gpio_free(SIM_GPIO);
    printk(KERN_INFO "XVS Sim: Stopped.\n");
}


module_init(sim_init);
module_exit(sim_exit);