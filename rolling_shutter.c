#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/gpio.h>
#include <linux/interrupt.h>
#include <linux/hrtimer.h>
#include <linux/ktime.h> 
#include <linux/delay.h>


MODULE_LICENSE("GPL");
MODULE_AUTHOR("Rolling Shutter Eric");
MODULE_DESCRIPTION("High Precision LED Sync for Rolling Shutter Camera");

// Configuration Parameters
// default values taken from the C++ code
static uint XVS_GPIO = 62;
module_param(XVS_GPIO, uint, 0444);
MODULE_PARM_DESC(XVS_GPIO, "GPIO Number for XVS Input");

static uint LED_GPIO = 63;
module_param(LED_GPIO, uint, 0444);
MODULE_PARM_DESC(LED_GPIO, "GPIO number for LED Output");

static ulong trigger_wait_ns = 32288300; //T1+T2
module_param(trigger_wait_ns, ulong, 0644);
MODULE_PARM_DESC(trigger_wait_ns, "Delay from XVS to Flash (ns)");

static ulong flash_duration_ns = 500000;
module_param(flash_duration_ns, ulong, 0644);
MODULE_PARM_DESC(flash_duration_ns, "Duration of LED Flash (ns)");


// Internal Variables 
static unsigned int irq_number;
static struct hrtimer sync_timer;
static ktime_t ktime_delay;


// Timer Callback ***
enum hrtimer_restart timer_callback(struct hrtimer *timer){
    //turn on LED
    gpio_set_value(LED_GPIO, 1);
    

    ndelay(flash_duration_ns);
    

    gpio_set_value(LED_GPIO, 0);
    

    return HRTIMER_NORESTART;
}

// Interrupt Handler
// triggered on XVS rising edge
static irqreturn_t xvs_irq_handler(int irq, void *dev_id){
    ktime_t now = ktime_get();
    ktime_delay = ktime_set(0, trigger_wait_ns);    // two arguments, secs and nanoseconds. first argument is the number of seconds which is 0 in this case

    //start timer
    hrtimer_start(&sync_timer, ktime_delay, HRTIMER_MODE_REL);
    return IRQ_HANDLED;
}


//  MODULE Init 
static int __init rs_init(void){
    int result =0;
    printk(KERN_INFO "Rolling Shutter: Initialising...\n");

    // 1. Request GPIOs
    if (!gpio_is_valid(XVS_GPIO) || !gpio_is_valid(LED_GPIO)){
        printk(KERN_ERR "Rolling Shutter: Invalid GPIO numbers.\n");
        return -ENODEV;
    }

    result = gpio_request(LED_GPIO, "sys_led_flash"); // when result = 0, it is a success
    if (result){
        printk(KERN_ERR "Rolling Shutter: Failed to request LED GPIO %d\n", LED_GPIO);
        return result;
    }
    gpio_direction_output(LED_GPIO, 0); // calls this only once. Sets the gpio as output and sets the start value as low. Later we use gpio_set_value

    //request XVS
    result = gpio_request(XVS_GPIO, "sys_xvs_input");
    if (result){
        printk(KERN_ERR "Rolling Shutter: Failed to request XVS GPIO %d\n", XVS_GPIO);
        gpio_free(LED_GPIO);
        return result;
    }
    gpio_direction_input(XVS_GPIO);
    
    //initialise high res timer
    hrtimer_init(&sync_timer, CLOCK_MONOTONIC, HRTIMER_MODE_REL);
    sync_timer.function = &timer_callback;
    
    // request interrupt
    irq_number = gpio_to_irq(XVS_GPIO);   // this irq number is only needed for interrupts. You register the interrupt function with this irq number that corresponds to the gpio pin
    if (irq_number < 0){
        printk(KERN_ERR "Rolling Shutter: Failed to map GPIO to IRQ\n");
        gpio_free(LED_GPIO);
        gpio_free(XVS_GPIO);
        return irq_number;
    }


    // request IRQ on RISING edge (0 -> 1 transition)
    result = request_irq(irq_number, (irq_handler_t)xvs_irq_handler, IRQF_TRIGGER_RISING, "rs_xvs_handler", NULL);
    if (result){
        printk(KERN_ERR "Rolling Shutter: Failed to request IRQ %d\n", result);
        gpio_free(LED_GPIO);
        gpio_free(XVS_GPIO);
        return result;
    }

    printk(KERN_INFO "Rolling Shutter: Module loaded. Waiting for XVS on GPIO %d\n", XVS_GPIO);
    return 0;

}


static void __exit rs_exit(void){
    //cancel timer if running
    hrtimer_cancel(&sync_timer);
    free_irq(irq_number, NULL);
    gpio_set_value(LED_GPIO, 0);
    gpio_free(LED_GPIO);
    gpio_free(XVS_GPIO);

    printk(KERN_INFO "Rolling Shutter: Module unloaded.\n");
}

module_init(rs_init);
module_exit(rs_exit);