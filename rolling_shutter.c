#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/gpio.h>
#include <linux/interrupt.h>
#include <linux/hrtimer.h>
#include <linux/ktime.h> 
#include <linux/pwm.h>
#include <linux/platform_device.h>
#include <linux/of.h>
#include <linux/slab.h>

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Rolling Shutter Eric");
MODULE_DESCRIPTION("PWM Sequenced LED Sync for Rolling Shutter Camera");

// --- Configuration Parameters (Sysfs) ---

static uint XVS_GPIO = 22; // Default, can be overridden
module_param(XVS_GPIO, uint, 0444);
MODULE_PARM_DESC(XVS_GPIO, "GPIO Number for XVS Input");

// Delays
static ulong trigger_wait_ns = 32288300; 
module_param(trigger_wait_ns, ulong, 0644);
MODULE_PARM_DESC(trigger_wait_ns, "Delay from XVS to Flash Start (ns)");

static ulong flash_duration_ns = 1000000; // 1ms default
module_param(flash_duration_ns, ulong, 0644);
MODULE_PARM_DESC(flash_duration_ns, "Duration of LED Flash (ns)");

// Intensity Control (Duty Cycle in Nanoseconds)
// Period is 20,000ns (50kHz). Duty must be <= 20000.
static uint intensity_vein = 10000; // 50% default
module_param(intensity_vein, uint, 0644);
MODULE_PARM_DESC(intensity_vein, "Vein LED On-Time (ns) per 50kHz cycle");

static uint intensity_red = 10000; 
module_param(intensity_red, uint, 0644);
MODULE_PARM_DESC(intensity_red, "Red LED On-Time (ns) per 50kHz cycle");

static uint intensity_ir = 10000; 
module_param(intensity_ir, uint, 0644);
MODULE_PARM_DESC(intensity_ir, "IR LED On-Time (ns) per 50kHz cycle");

// --- Hardware Definitions ---

// GPIO Pins from your Diagram
#define GPIO_720_850_SEL 40  // 0=850nm, 1=720nm
#define GPIO_BANK_N      35  // North
#define GPIO_BANK_E      33  // East (Assuming order, adjust if needed)
#define GPIO_BANK_S      31  // South
#define GPIO_BANK_W      29  // West

// PWM Period for 50kHz
#define PWM_PERIOD_NS 20000 

// Sequence Definition
enum led_type { TYPE_VEIN, TYPE_RED, TYPE_IR };
enum direction { DIR_NONE, DIR_N, DIR_E, DIR_S, DIR_W };

struct sequence_step {
    enum led_type type;
    enum direction dir;
};

// The 11-step Sequence
// 1. Vein, 2-5. Red NESW, 6. Vein, 7-10. IR NESW, 11. Vein
static const struct sequence_step capture_sequence[] = {
    { TYPE_VEIN, DIR_NONE },
    { TYPE_RED,  DIR_N },
    { TYPE_RED,  DIR_E },
    { TYPE_RED,  DIR_S },
    { TYPE_RED,  DIR_W },
    { TYPE_VEIN, DIR_NONE },
    { TYPE_IR,   DIR_N },
    { TYPE_IR,   DIR_E },
    { TYPE_IR,   DIR_S },
    { TYPE_IR,   DIR_W },
    { TYPE_VEIN, DIR_NONE }
};
#define SEQ_LEN (sizeof(capture_sequence)/sizeof(struct sequence_step))

// Internal State
struct rs_data {
    struct pwm_device *pwm_vein;
    struct pwm_device *pwm_red;
    struct pwm_device *pwm_ir;
    
    int irq_number;
    struct hrtimer flash_timer;
    int seq_index;
    bool is_flashing; // Timer state tracker
};

static struct rs_data *ctx; // Global pointer for simplicity in module

// --- Helper Functions ---

static void set_mux_gpios(enum direction dir, int is_720nm) {
    // Set Color Select (Pin 40): 1 = 720nm (Red), 0 = 850nm (IR/Vein)
    gpio_set_value(GPIO_720_850_SEL, is_720nm);

    // Reset all banks to 0 first (Active High assumption)
    // Adjust logic if your MOSFETs are Active Low
    gpio_set_value(GPIO_BANK_N, 0);
    gpio_set_value(GPIO_BANK_E, 0);
    gpio_set_value(GPIO_BANK_S, 0);
    gpio_set_value(GPIO_BANK_W, 0);

    // Activate specific bank
    switch(dir) {
        case DIR_N: gpio_set_value(GPIO_BANK_N, 1); break;
        case DIR_E: gpio_set_value(GPIO_BANK_E, 1); break;
        case DIR_S: gpio_set_value(GPIO_BANK_S, 1); break;
        case DIR_W: gpio_set_value(GPIO_BANK_W, 1); break;
        default: break;
    }
}

// --- Timer Callback ---
enum hrtimer_restart timer_callback(struct hrtimer *timer){
    struct rs_data *d = ctx;
    ktime_t interval;

    if (!d->is_flashing) {
        // --- START OF FLASH ---
        
        // 1. Get current step details
        struct sequence_step step = capture_sequence[d->seq_index];
        struct pwm_device *active_pwm = NULL;
        int duty_ns = 0;

        // 2. Configure Hardware
        switch(step.type) {
            case TYPE_VEIN:
                active_pwm = d->pwm_vein;
                duty_ns = intensity_vein;
                set_mux_gpios(DIR_NONE, 0); // 850nm mode
                break;
            case TYPE_RED:
                active_pwm = d->pwm_red;
                duty_ns = intensity_red;
                set_mux_gpios(step.dir, 1); // 720nm mode
                break;
            case TYPE_IR:
                active_pwm = d->pwm_ir;
                duty_ns = intensity_ir;
                set_mux_gpios(step.dir, 0); // 850nm mode
                break;
        }

        // 3. Update PWM Config (Intensity) and Enable
        if (active_pwm) {
            // Safety clamp
            if (duty_ns > PWM_PERIOD_NS) duty_ns = PWM_PERIOD_NS;
            
            pwm_config(active_pwm, duty_ns, PWM_PERIOD_NS);
            pwm_enable(active_pwm);
        }

        // 4. Schedule "Turn Off"
        d->is_flashing = true;
        interval = ktime_set(0, flash_duration_ns);
        hrtimer_forward_now(timer, interval);
        return HRTIMER_RESTART;

    } else {
        // --- END OF FLASH ---
        
        // 1. Disable All PWMs (Brute force safety)
        pwm_disable(d->pwm_vein);
        pwm_disable(d->pwm_red);
        pwm_disable(d->pwm_ir);
        
        // 2. Reset GPIOs (Optional, saves power/safety)
        gpio_set_value(GPIO_BANK_N, 0);
        gpio_set_value(GPIO_BANK_E, 0);
        gpio_set_value(GPIO_BANK_S, 0);
        gpio_set_value(GPIO_BANK_W, 0);

        // 3. Advance Sequence
        d->seq_index++;
        if (d->seq_index >= SEQ_LEN) {
            d->seq_index = 0;
        }

        // 4. Stop Timer (wait for next XVS IRQ)
        d->is_flashing = false;
        return HRTIMER_NORESTART;
    }
}

// --- IRQ Handler ---
static irqreturn_t xvs_irq_handler(int irq, void *dev_id){
    ktime_t ktime_delay = ktime_set(0, trigger_wait_ns);
    
    // If timer is already running (overlap), do nothing or restart? 
    // Usually cameras trigger slower than exposure, so we assume idle.
    
    // Start timer for the "Delay from XVS to Flash"
    // The callback will see is_flashing = false and start the flash
    ctx->is_flashing = false; 
    hrtimer_start(&ctx->flash_timer, ktime_delay, HRTIMER_MODE_REL);
    
    return IRQ_HANDLED;
}

// --- Platform Driver Probe/Remove ---

static int rs_probe(struct platform_device *pdev) {
    struct device *dev = &pdev->dev;
    int ret;
    int gpios[] = {GPIO_720_850_SEL, GPIO_BANK_N, GPIO_BANK_E, GPIO_BANK_S, GPIO_BANK_W};
    const char* labels[] = {"rs_sel", "rs_bank_n", "rs_bank_e", "rs_bank_s", "rs_bank_w"};
    int i;

    printk(KERN_INFO "Rolling Shutter: Probing...\n");

    ctx = devm_kzalloc(dev, sizeof(struct rs_data), GFP_KERNEL);
    if (!ctx) return -ENOMEM;

    // 1. Get PWMs by name (matches DTS pwm-names)
    ctx->pwm_vein = devm_pwm_get(dev, "pwm_vein");
    if (IS_ERR(ctx->pwm_vein)) return PTR_ERR(ctx->pwm_vein);

    ctx->pwm_red = devm_pwm_get(dev, "pwm_red");
    if (IS_ERR(ctx->pwm_red)) return PTR_ERR(ctx->pwm_red);

    ctx->pwm_ir = devm_pwm_get(dev, "pwm_ir");
    if (IS_ERR(ctx->pwm_ir)) return PTR_ERR(ctx->pwm_ir);

    // 2. Request GPIOs
    // Array of all MUX GPIOs
    
    
    

    for(i=0; i<5; i++) {
        if(gpio_request(gpios[i], labels[i])) {
             printk(KERN_ERR "Rolling Shutter: Failed GPIO %d\n", gpios[i]);
             return -EBUSY;
        }
        gpio_direction_output(gpios[i], 0);
    }
    
    // Request XVS Input
    if(gpio_request(XVS_GPIO, "rs_xvs")) {
        printk(KERN_ERR "Rolling Shutter: Failed XVS GPIO %d\n", XVS_GPIO);
        return -EBUSY;
    }
    gpio_direction_input(XVS_GPIO);

    // 3. Setup Timer
    hrtimer_init(&ctx->flash_timer, CLOCK_MONOTONIC, HRTIMER_MODE_REL);
    ctx->flash_timer.function = &timer_callback;

    // 4. Setup IRQ
    ctx->irq_number = gpio_to_irq(XVS_GPIO);
    ret = request_irq(ctx->irq_number, (irq_handler_t)xvs_irq_handler, 
                      IRQF_TRIGGER_RISING, "rs_xvs_handler", NULL);
    if (ret) {
        printk(KERN_ERR "Rolling Shutter: Failed IRQ request\n");
        return ret;
    }

    printk(KERN_INFO "Rolling Shutter: Ready. Seq Length: %lu\n", SEQ_LEN);
    return 0;
}

static int rs_remove(struct platform_device *pdev) {
    hrtimer_cancel(&ctx->flash_timer);
    free_irq(ctx->irq_number, NULL);
    
    // Disable PWMs
    pwm_disable(ctx->pwm_vein);
    pwm_disable(ctx->pwm_red);
    pwm_disable(ctx->pwm_ir);

    // Free GPIOs
    gpio_free(GPIO_720_850_SEL);
    gpio_free(GPIO_BANK_N);
    gpio_free(GPIO_BANK_E);
    gpio_free(GPIO_BANK_S);
    gpio_free(GPIO_BANK_W);
    gpio_free(XVS_GPIO);

    printk(KERN_INFO "Rolling Shutter: Removed.\n");
    return 0;
}

// Match the compatible string in your DTS
static const struct of_device_id rs_dt_ids[] = {
    { .compatible = "rs,led-control", },
    { }
};
MODULE_DEVICE_TABLE(of, rs_dt_ids);

static struct platform_driver rs_driver = {
    .driver = {
        .name = "rs_led_control",
        .of_match_table = rs_dt_ids,
    },
    .probe = rs_probe,
    .remove = rs_remove,
};

module_platform_driver(rs_driver);