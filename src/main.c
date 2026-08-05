#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>


// get led  node from the DTS
#define LED_NODE DT_ALIAS(led1)

//set stack size and priority
#define STACK_SIZE 1024
#define PRIORITY_B 2
#define PRIORITY_A 5


//Thread Init
struct k_thread thread_a;
struct k_thread thread_b;
// struct k_thread thread_c;


// Thread stack init K_THREAD_STACK_DEFINE(thread_name , stack_size) it is just reserver the Memory 
K_THREAD_STACK_DEFINE(stack_a,STACK_SIZE);
K_THREAD_STACK_DEFINE(stack_b,STACK_SIZE);
// K_THREAD_STACK_DEFINE(stack_c,STACK_SIZE);

static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET(LED_NODE, gpios);



void task_a(void *p1, void *p2, void *p3){
    while (1){
        k_sched_lock();
        printk("START A ");
        for (volatile int i =0 ;i < 50000000;i++){
           
        }
        k_sched_unlock();
    }
}

void task_b(void *p1, void *p2, void *p3){
    while(1){
    printk("Thread From B\n");
       k_sleep(K_MSEC(500));
    }
}


// void task_c(void *p1, void *p2, void *p3){
//     while(1){
//         printk("Thread C\n");
//         k_sleep(K_SECONDS(1));
//     }
// }



int main(void)
{
    if (!device_is_ready(led.port)) {
        printk("Device is not ready\n");
        return 0;
    }

    gpio_pin_configure_dt(&led, GPIO_OUTPUT_ACTIVE);
    k_thread_create(&thread_b,stack_b,STACK_SIZE,task_b,NULL,NULL,NULL,PRIORITY_B,0,K_FOREVER);
    k_thread_create(&thread_a,stack_a,STACK_SIZE,task_a,NULL,NULL,NULL,PRIORITY_A,0,K_FOREVER);
    // k_thread_create(&thread_c,stack_c,STACK_SIZE,task_c,NULL,NULL,NULL,PRIORITY,0,K_NO_WAIT);


    k_thread_start(&thread_a);
    k_thread_start(&thread_b);
    while (1) {
        gpio_pin_toggle_dt(&led);
        k_msleep(1000);
    }
}


