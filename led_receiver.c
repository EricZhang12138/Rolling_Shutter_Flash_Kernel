#include <linux/module.h>
#include <linux/init.h>
#include <linux/gpio.h>
#include <linux/interrupt.h>

MODULE_LICENSE("GPL");
MODULE_AUTHOR("led_sim_eric");
MODULE_DESCRIPTION("simulating LED behaviour for testing");

uint GPIO_LED = 138;
module_param(GPIO_LED, uint, 0444);
MODULE_PARM_DESC(GPIO_LED, "GPIO Number for LED simulator");

static int irq_number;

static irqreturn_t LED_irq_handler(int irq, void *dev_id){
    // raw nanoseconds
    u64 now = ktime_get_ns();
    
    trace_printk("LED_RESING_EDGE: %llu\n", now);

    return IRQ_HANDLED;

}





static int __init LED_Initialise(void){
    int result = 0;
    if(!gpio_is_valid(GPIO_LED)){
        printk(KERN_ERR "LED Sim: Invalid GPIO\n");
        return -ENODEV;
    }

    result = gpio_request(GPIO_LED, "LED_simulator");
    if (result){
        printk(KERN_ERR "LED Sim: Failed to request GPIO %u\n", GPIO_LED);
        return result;
    }

    gpio_direction_input(GPIO_LED);

    // request interrupt
    irq_number = gpio_to_irq(GPIO_LED);   // this irq number is only needed for interrupts. You register the interrupt function with this irq number that corresponds to the gpio pin
    if (irq_number < 0){
        printk(KERN_ERR "LED simulator: Failed to map GPIO to IRQ\n");
        gpio_free(GPIO_LED);
        return irq_number;
    }

    // request IRQ on RISING edge (0 -> 1 transition)
    result = request_irq(irq_number, (irq_handler_t)LED_irq_handler, IRQF_TRIGGER_RISING, "rs_xvs_handler", NULL);
    if (result){
        printk(KERN_ERR "Rolling Shutter: Failed to request IRQ %d\n", result);
        gpio_free(GPIO_LED);
        return result;
    }

    printk(KERN_INFO "LED sim: High-Speed listener started. View logs in /sys/kernel/debug/tracing/trace_pipe\n");
    return 0;


}


static void __exit LED_exit(void){
    gpio_free(GPIO_LED);
    free_irq(irq_number, NULL);
    printk(KERN_INFO "LED Sim: Stopped.\n");
}


module_init(LED_Initialise);
module_exit(LED_exit);