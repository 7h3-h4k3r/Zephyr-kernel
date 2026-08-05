
# Lesson 1 – Why do we need a Scheduler?

Imagine your RP2040 board has three jobs.

```
Temperature Sensor
LED Blinking
UART Logging
```

All three need to run "at the same time."

But RP2040 has only **one Cortex-M0+ core** (or two cores, but Zephyr typically schedules threads per core). A single core can execute **only one instruction at a time**.

Without a scheduler:

```c
while (1)
{
    read_sensor();
}
```

The CPU never reaches

```
LED

UART
```

They never execute.

---

## Solution

Create three threads.

```
Thread 1

Read Sensor
```

```
Thread 2

Blink LED
```

```
Thread 3

UART
```

Now somebody has to decide

```
Who runs first?

Who waits?

Who gets CPU next?
```

That "somebody" is

# Scheduler

Think of it like a traffic police officer.

```
CPU

        |
        ▼

 Scheduler

 /     |      \
T1    T2     T3
```

The scheduler gives the CPU to one thread at a time.

---

# Real-world examples

### Example 1: Smart Door Lock

Tasks:

```
Read Fingerprint

Open Motor

Display LCD

WiFi Upload
```

All four are separate threads.

Scheduler decides which executes.

---

### Example 2: Drone

Threads:

```
Gyroscope

Motor Control

GPS

Telemetry

Battery Monitor
```

Motor control must execute before telemetry.

Scheduler handles that.

---

### Example 3: IoT Weather Station

Threads

```
BMP280

MQTT

OLED Display

Button

Data Logging
```

Each becomes a thread.

---

# Why not use while loops?

Many beginners write

```c
while (1)
{
    read_temp();

    display();

    mqtt_publish();

    save_sd();
}
```

Problems:

If MQTT takes

```
300 ms
```

Everything else waits.

The sensor cannot update until MQTT finishes.

---

Using threads

```
Sensor Thread

MQTT Thread

Display Thread

Logger Thread
```

The scheduler switches between them, making the system much more responsive.

---

# Experiment 1

Create **three threads** that only print messages.

```c
Thread A
```

prints

```
AAAAAAAA
```

```c
Thread B
```

prints

```
BBBBBBBB
```

```c
Thread C
```

prints

```
CCCCCCCC
```

Each waits one second between prints.

Expected output:

```
AAAA
BBBB
CCCC
AAAA
BBBB
CCCC
...
```

### Code

```c
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

#define STACK_SIZE 1024
#define PRIORITY 5

K_THREAD_STACK_DEFINE(stack_a, STACK_SIZE);
K_THREAD_STACK_DEFINE(stack_b, STACK_SIZE);
K_THREAD_STACK_DEFINE(stack_c, STACK_SIZE);

struct k_thread thread_a;
struct k_thread thread_b;
struct k_thread thread_c;

void task_a(void *a, void *b, void *c)
{
    while (1) {
        printk("Thread A\n");
        k_sleep(K_SECONDS(1));
    }
}

void task_b(void *a, void *b, void *c)
{
    while (1) {
        printk("Thread B\n");
        k_sleep(K_SECONDS(1));
    }
}

void task_c(void *a, void *b, void *c)
{
    while (1) {
        printk("Thread C\n");
        k_sleep(K_SECONDS(1));
    }
}

int main(void)
{
    k_thread_create(&thread_a, stack_a, STACK_SIZE,
                    task_a, NULL, NULL, NULL,
                    PRIORITY, 0, K_NO_WAIT);

    k_thread_create(&thread_b, stack_b, STACK_SIZE,
                    task_b, NULL, NULL, NULL,
                    PRIORITY, 0, K_NO_WAIT);

    k_thread_create(&thread_c, stack_c, STACK_SIZE,
                    task_c, NULL, NULL, NULL,
                    PRIORITY, 0, K_NO_WAIT);

    while (1) {
        k_sleep(K_SECONDS(10));
    }
}
```

---

# What should you observe?

Ask yourself these questions while running it:

1. Do all three threads execute?
2. Which thread prints first?
3. Is the order always the same?
4. What happens if you change one thread's sleep to `500 ms`?
5. What happens if one thread removes `k_sleep()` completely?

These observations will help you understand **why a scheduler exists**.

---

## After you finish this experiment, we'll move to **Lesson 2: What exactly is a Thread?**

In that lesson, we'll open up the internals of `k_thread`:

* what `K_THREAD_STACK_DEFINE()` actually allocates,
* why every thread needs its own stack,
* what `k_thread_create()` really does inside the kernel,
* and how the scheduler stores and manages thread information.

We'll continue one lesson and one experiment at a time so you build a solid understanding rather than just memorizing APIs.
Excellent. Don't rush this. From now on, we'll understand **what happens inside the Zephyr kernel**, not just how to call APIs.

---

# Lesson 2 – What is a Thread?

Most beginners think:

> "A thread is just a function."

❌ That's not true.

A thread is **a function + its own stack + CPU context + metadata managed by the scheduler**.

---

# Imagine Your CPU

Your CPU has only one brain.

```text
CPU
```

But you want to do

```text
Read Sensor
Blink LED
Send MQTT
Update LCD
```

Each becomes a thread.

---

# Inside Zephyr

When you create

```c
k_thread_create(...)
```

Zephyr creates something like this internally.

```text
+----------------------+
| Thread Control Block |
| (struct k_thread)    |
+----------------------+
| Priority             |
| State                |
| Stack Pointer        |
| Registers            |
| Entry Function       |
| Timeout              |
| Ready Queue Links    |
+----------------------+
```

This structure is called

## Thread Control Block (TCB)

Every thread has one.

---

# What is inside a Thread?

Suppose

```c
void sensor_thread(void)
{
    while (1)
    {
        read_sensor();
    }
}
```

The thread is NOT only this function.

It actually looks like

```text
Thread

├── Function
├── Stack
├── Registers
├── Priority
├── State
├── Stack Pointer
├── Program Counter
└── Thread ID
```

---

# Why does every thread need its own stack?

Suppose

```c
void task(void)
{
    int x = 10;

    foo();
}
```

Where is

```c
x
```

stored?

Inside the stack.

Now imagine

```text
Thread A
```

uses

```text
Stack A
```

and

```text
Thread B
```

uses

```text
Stack B
```

Otherwise

```text
Thread A

x = 10

↓

Thread B

x becomes overwritten

↓

Crash
```

Every thread **must** have its own stack.

---

# Visual

```text
RAM

+------------------+
| Stack Thread A   |
+------------------+

+------------------+
| Stack Thread B   |
+------------------+

+------------------+
| Stack Thread C   |
+------------------+
```

---

# What is inside the Stack?

Example

```c
void foo()
{
    int a = 10;
    int b = 20;
}
```

Stack contains

```text
Return Address

a

b

Registers
```

Every function call pushes data onto the stack.

---

# What is Context?

Suppose CPU is executing

```c
int x = 5;

x++;

foo();
```

CPU registers might be

```text
PC

SP

R0

R1

R2
```

When switching threads,

Zephyr saves

```text
PC

SP

Registers
```

This saved information is called the **thread context**.

---

# Context Switch Example

Suppose

Thread A

```text
x = 100
```

Scheduler switches.

Now

Thread B

```text
y = 500
```

Later

Scheduler returns to Thread A.

How does Thread A continue exactly where it stopped?

Because Zephyr restores

```text
Registers

Stack Pointer

Program Counter
```

Nothing is lost.

---

# Thread States

Every thread is always in one state.

```text
Ready

Running

Sleeping

Waiting

Suspended

Dead
```

Example

```text
Running

↓

k_sleep()

↓

Sleeping

↓

Wakeup

↓

Ready

↓

Running
```

---

# What does `K_THREAD_STACK_DEFINE()` do?

Example

```c
K_THREAD_STACK_DEFINE(my_stack, 1024);
```

This **does not create a thread**.

It only reserves memory.

Like

```text
RAM

+----------------------+
| 1024 Bytes           |
| Reserved for Thread  |
+----------------------+
```

No thread exists yet.

---

# What does `k_thread_create()` do?

```c
k_thread_create(...)
```

This:

1. Uses your reserved stack.
2. Initializes a `struct k_thread`.
3. Sets the priority.
4. Sets the entry function.
5. Places the thread in the Ready queue.
6. Lets the scheduler run it when appropriate.

---

# Experiment 2 – Stack Isolation

Create two threads.

```c
void thread1(void *a, void *b, void *c)
{
    int counter = 0;

    while (1)
    {
        counter++;

        printk("Thread1 Counter = %d\n", counter);

        k_sleep(K_SECONDS(1));
    }
}
```

Second thread

```c
void thread2(void *a, void *b, void *c)
{
    int counter = 100;

    while (1)
    {
        counter++;

        printk("Thread2 Counter = %d\n", counter);

        k_sleep(K_SECONDS(1));
    }
}
```

Expected output

```text
Thread1 Counter = 1
Thread2 Counter = 101
Thread1 Counter = 2
Thread2 Counter = 102
Thread1 Counter = 3
Thread2 Counter = 103
```

### What does this prove?

Even though both threads use a local variable named `counter`, they don't interfere with each other because each thread has its **own stack**.

If they shared the same stack, the values would become corrupted.

---

# Summary

At this point, you should understand:

* A thread is **more than a function**.
* Every thread has its own **Thread Control Block (TCB)**.
* Every thread has its own **stack**.
* The stack stores local variables, return addresses, and function call information.
* During a context switch, Zephyr saves and restores the thread's CPU context.
* `K_THREAD_STACK_DEFINE()` allocates stack memory.
* `k_thread_create()` creates and registers the thread with the scheduler.

---

## Next Lesson (Lesson 3)

We'll cover **Thread States** in depth:

* Ready
* Running
* Waiting
* Sleeping
* Suspended
* Dead

You'll write a program that deliberately moves a thread through each state so you can observe exactly how the scheduler behaves. This is one of the most important concepts in RTOS development.
Perfect. This is one of the most important lessons in RTOS. Once you understand **thread states**, semaphores, mutexes, queues, and events will make much more sense.

---

# Lesson 3 – Thread States

A thread is **always in exactly one state**.

Think of it like a person.

```text
Sleeping
↓

Wake up

↓

Ready

↓

Working

↓

Waiting

↓

Working
```

A Zephyr thread behaves the same way.

---

# The 6 Main States

```text
           +---------+
           |  Ready  |
           +---------+
                |
                | Scheduler selects
                v
          +-----------+
          | Running   |
          +-----------+
           /    |    \
          /     |     \
         v      v      v
  Sleeping  Waiting  Suspended
       |        |         |
       +--------+---------+
                |
                v
             Ready
```

Let's learn them one by one.

---

# 1. Ready State

**Meaning:**

> "I'm ready to run, but the CPU is busy."

Example:

```text
Thread A  Running

Thread B  Ready

Thread C  Ready
```

There is only one CPU.

So B and C wait in the **Ready Queue**.

---

### Example

```c
printk("Hello");
```

Thread A is running.

Suddenly

```c
k_thread_create(...)
```

creates Thread B.

Now

```text
Thread A → Running

Thread B → Ready
```

The scheduler will decide when Thread B gets the CPU.

---

# 2. Running State

This is simple.

Running means

> "The CPU is executing this thread right now."

Example

```text
CPU

↓

Thread A
```

Only **one** thread per CPU can be Running.

---

# 3. Sleeping State

A thread voluntarily says

> "Don't run me for some time."

Example

```c
k_sleep(K_SECONDS(5));
```

State transition

```text
Running

↓

Sleeping

(5 seconds)

↓

Ready
```

Notice

After sleeping finishes

The thread **does not immediately run**.

It first becomes **Ready**.

Then the scheduler decides when it executes.

---

# Experiment 1

```c
while (1)
{
    printk("Sensor Reading\n");

    k_sleep(K_SECONDS(2));
}
```

Observe

```text
Running

↓

Sleeping

↓

Ready

↓

Running
```

---

# 4. Waiting State

Waiting means

> "I'm waiting for something."

That "something" might be

* Semaphore
* Mutex
* Queue
* Event
* Message
* Signal

Example

```c
k_sem_take(&sem, K_FOREVER);
```

Suppose semaphore is unavailable.

```text
Running

↓

Waiting
```

Later another thread executes

```c
k_sem_give(&sem);
```

Now

```text
Waiting

↓

Ready

↓

Running
```

Notice

It never jumps directly to Running.

It always becomes Ready first.

---

# Experiment 2

```c
k_sem_take(&my_sem, K_FOREVER);
```

Don't give the semaphore.

The thread waits forever.

Then

```c
k_sem_give(&my_sem);
```

Watch it wake up.

---

# 5. Suspended State

This is different from Sleeping.

Sleeping

```text
"I'll wake up myself."
```

Suspended

```text
"Someone else must wake me."
```

Suspend

```c
k_thread_suspend(thread_id);
```

Resume

```c
k_thread_resume(thread_id);
```

Transition

```text
Running

↓

Suspended

↓

Resume

↓

Ready
```

---

### Example

Imagine

```text
Motor Thread
```

You temporarily disable it.

```c
k_thread_suspend(&motor_thread);
```

Now it never executes.

Later

```c
k_thread_resume(&motor_thread);
```

Now scheduler can execute it again.

---

# 6. Dead State

When a thread finishes

```c
void task(...)
{
    printk("Done");
}
```

It returns.

The thread becomes

```text
Dead
```

Scheduler never runs it again.

---

# Complete State Diagram

```text
                Create
                  |
                  v
             +---------+
             |  Ready  |
             +---------+
                  |
                  | Scheduler
                  v
             +----------+
             | Running  |
             +----------+
              |   |   |
              |   |   |
              |   |   +------------------+
              |   |                      |
              |   v                      |
              | Waiting                  |
              |                          |
              v                          |
          Sleeping                       |
              |                          |
              +-----------+--------------+
                          |
                          v
                       Ready

Running
   |
Suspend
   v
Suspended
   |
Resume
   v
Ready

Running
   |
Return
   v
Dead
```

---

# Real Example

Suppose your IoT project has

```text
Temperature Thread

MQTT Thread

LCD Thread
```

Initially

```text
Ready

Ready

Ready
```

Scheduler picks

```text
Temperature
```

After reading

```c
k_sleep(K_SECONDS(2));
```

Now

```text
Temperature → Sleeping
```

Scheduler runs

```text
MQTT
```

MQTT waits for Wi-Fi

```text
Waiting
```

Scheduler runs

```text
LCD
```

LCD finishes

```text
Sleeping
```

Temperature timer expires

```text
Sleeping

↓

Ready
```

Scheduler runs Temperature again.

This cycle repeats continuously.

---

# Mini Experiment (Highly Recommended)

Create **three threads**.

### Thread A

```c
while (1)
{
    printk("A Running\n");
    k_sleep(K_SECONDS(2));
}
```

### Thread B

```c
while (1)
{
    printk("B Running\n");
    k_sleep(K_SECONDS(1));
}
```

### Thread C

```c
while (1)
{
    printk("C Running\n");
    k_sleep(K_MSEC(500));
}
```

Observe:

* Which thread prints most often?
* Which one spends the longest time sleeping?
* Notice that sleeping threads do **not** consume CPU time.

---

# Key Takeaways

| State     | Meaning                      | Example API             |
| --------- | ---------------------------- | ----------------------- |
| Ready     | Can run, waiting for CPU     | `k_thread_create()`     |
| Running   | Currently executing          | Scheduler selected it   |
| Sleeping  | Waiting for time to expire   | `k_sleep()`             |
| Waiting   | Waiting for a resource/event | `k_sem_take()`          |
| Suspended | Disabled until resumed       | `k_thread_suspend()`    |
| Dead      | Finished execution           | Thread function returns |

---

## Next Lesson – Priority Scheduling

This is where the scheduler's decision-making really begins.

You'll learn:

* Why **lower numbers mean higher priority** in Zephyr.
* Cooperative priorities (`-CONFIG_NUM_COOP_PRIORITIES` to `-1`) vs. preemptive priorities (`0` and above).
* How the scheduler chooses between multiple ready threads.
* What happens when a **high-priority thread becomes ready** while a lower-priority thread is running.
* Experiments that let you watch preemption happen in real time.

After that lesson, you'll understand **why your threads execute in a particular order**, not just that they do.
Excellent. This is the **heart of every RTOS**. If you understand priority scheduling, you'll understand why your programs behave the way they do.

# Lesson 4 – Priority Scheduling

---

# First Question

Suppose you have these three threads:

```text
Thread A  → Read Temperature
Thread B  → Blink LED
Thread C  → Emergency Stop Button
```

Which one is the most important?

Obviously,

```text
Emergency Stop Button
```

If someone presses the emergency button, the system must react **immediately**.

This is why RTOS uses **priorities**.

---

# What is Priority?

Priority tells the scheduler:

> "This thread is more important than others."

The scheduler always chooses the **highest-priority Ready thread**.

---

# Zephyr Priority Rules

This is where many beginners get confused.

In Zephyr:

```text
Smaller Number = Higher Priority
```

Example:

```text
Priority 0   ← Highest preemptive priority
Priority 1
Priority 2
Priority 3
Priority 4
Priority 5
Priority 6
Priority 7
...
```

So,

```text
Priority 2
```

is **higher** than

```text
Priority 5
```

---

# Cooperative vs Preemptive Priorities

Zephyr has **two priority ranges**.

```text
Negative priorities
```

```text
-1
-2
-3
```

These are **cooperative threads**.

---

```text
0
1
2
3
4
5
...
```

These are **preemptive threads**.

We'll study the difference in the next lessons. For now, we'll use only **preemptive** priorities.

---

# Example 1

Suppose

```text
Thread A Priority = 5

Thread B Priority = 2

Thread C Priority = 7
```

All become Ready.

Who executes?

Scheduler checks:

```text
A = 5

B = 2

C = 7
```

Smallest number wins.

Result:

```text
Thread B
```

---

# Example 2

Thread A is already running.

```text
Running

↓

Thread A (Priority 5)
```

Suddenly,

Thread B becomes Ready.

```text
Priority 2
```

Scheduler immediately switches.

```text
A Running

↓

B Ready

↓

Scheduler

↓

B Running
```

This is called

# Preemption

A higher-priority thread interrupts a lower-priority one.

---

# Example 3

Suppose

```text
Thread A Priority = 2

Thread B Priority = 2

Thread C Priority = 2
```

Who executes?

Since priorities are equal,

Scheduler chooses

```text
The thread waiting the longest.
```

If time slicing is enabled, they'll also take turns.

---

# Real IoT Example

Imagine your weather station.

```text
Sensor Thread

MQTT Thread

OLED Thread

Button Thread
```

Possible priorities:

| Thread | Priority |
| ------ | -------- |
| Button | 1        |
| Sensor | 2        |
| MQTT   | 4        |
| OLED   | 5        |

Why?

Button presses should be handled first.

Sensor readings are important.

Sending data to MQTT can wait a little.

Updating the display is the least urgent.

---

# Bad Priority Design

Imagine

```text
LED Blink

Priority = 1

Emergency Stop

Priority = 5
```

Now LED blinking is more important than stopping the motor.

That is a design mistake.

Always assign priorities based on **how critical the task is**, not how often it runs.

---

# Experiment 1 – Different Priorities

Create three threads.

### Thread A

Priority:

```text
5
```

Code:

```c
while (1)
{
    printk("Thread A\n");
    k_sleep(K_MSEC(500));
}
```

---

### Thread B

Priority

```text
3
```

```c
while (1)
{
    printk("Thread B\n");
    k_sleep(K_MSEC(500));
}
```

---

### Thread C

Priority

```text
1
```

```c
while (1)
{
    printk("Thread C\n");
    k_sleep(K_MSEC(500));
}
```

Observe:

* Which thread runs first after startup?
* Do all threads eventually run?
* Does changing priorities affect the order?

Because all three call `k_sleep()`, each voluntarily gives up the CPU, so every thread gets opportunities to execute.

---

# Experiment 2 – Watch Preemption

Thread A (lower priority):

```c
while (1)
{
    printk("Low Priority Working...\n");

    for (volatile int i = 0; i < 1000000; i++) {
    }
}
```

Priority:

```text
5
```

Thread B (higher priority):

```c
while (1)
{
    printk("High Priority\n");

    k_sleep(K_SECONDS(2));
}
```

Priority:

```text
2
```

### What happens?

* Most of the time, Thread A runs because Thread B is sleeping.
* Every 2 seconds, Thread B wakes up.
* As soon as it becomes **Ready**, the scheduler immediately switches to it because it has a higher priority.
* After Thread B finishes and sleeps again, Thread A resumes where it left off.

This is one of the clearest demonstrations of **preemptive scheduling**.

---

# Things to Try

After running the experiments:

1. Change Thread A from priority **5** to **0**.
2. Change Thread B from **2** to **6**.
3. Make all threads priority **3**.
4. Remove `k_sleep()` from one thread and observe how it affects the others.

Each change teaches you something about how the scheduler makes decisions.

---

# Summary

The scheduler follows a simple rule:

```text
1. Collect all Ready threads.
2. Find the highest priority (smallest number).
3. Run that thread.
4. If a higher-priority thread becomes Ready later,
   immediately switch to it (for preemptive threads).
```

---

## Before the next lesson

Think about this question:

> **If two threads have the same priority and neither ever calls `k_sleep()`, how can both get CPU time?**

The answer is **time slicing**, but before that we'll study **cooperative vs. preemptive scheduling** in depth, because understanding those two models makes time slicing much easier to grasp.
Awesome! You're understanding the concepts instead of memorizing APIs. That's exactly how RTOS should be learned.

---

# Lesson 5 – Cooperative vs Preemptive Scheduling

This is probably the **most important lesson** in Zephyr scheduling.

After this lesson, you'll understand why some threads "take over" the CPU while others can be interrupted immediately.

---

# First, imagine a classroom

There are two students.

```text
Student A
Student B
```

There is only **one microphone** (CPU).

---

## Case 1 – Cooperative

Teacher says:

> "Whoever has the microphone can keep talking until they decide to give it to someone else."

Student A starts talking.

```text
Student A
↓
Talking...
↓
Talking...
↓
Talking...
↓
Talking...
```

Student B is waiting.

Student A must voluntarily say:

> "I'm done. You can talk."

This is **Cooperative Scheduling**.

---

## Case 2 – Preemptive

Teacher says:

> "If someone more important needs the microphone, I'll take it away immediately."

Student A is talking.

Suddenly the Principal enters.

Teacher immediately gives the microphone to the Principal.

This is **Preemptive Scheduling**.

---

# Cooperative Scheduling

A cooperative thread **cannot be preempted by another thread**.

It keeps running until it:

* calls `k_sleep()`
* calls `k_yield()`
* waits on something (`k_sem_take()`, etc.)
* finishes execution

---

## Timeline

```text
CPU

↓

Thread A

↓

Thread A

↓

Thread A

↓

Thread A

↓

k_sleep()

↓

Scheduler chooses Thread B
```

Notice:

Nobody interrupted Thread A.

It stopped on its own.

---

# Zephyr Cooperative Priorities

Cooperative priorities are **negative numbers**.

Example:

```text
-3

-2

-1
```

These are cooperative threads.

---

# Example

Thread A

Priority

```text
-1
```

Thread B

Priority

```text
2
```

Who wins?

Answer:

```text
Thread A
```

Even if Thread B is ready,

Thread A keeps executing until it blocks or yields.

---

# Experiment 1 – Cooperative Thread

Create

Thread A

Priority

```text
-1
```

Code

```c
while (1)
{
    printk("Cooperative Thread\n");
}
```

Thread B

Priority

```text
2
```

```c
while (1)
{
    printk("Preemptive Thread\n");
}
```

Run it.

Expected output:

```text
Cooperative Thread
Cooperative Thread
Cooperative Thread
Cooperative Thread
...
```

Why?

Because Thread A never gives up the CPU.

---

# Now add

```c
k_yield();
```

```c
while (1)
{
    printk("Cooperative\n");

    k_yield();
}
```

Now output becomes

```text
Cooperative

Preemptive

Cooperative

Preemptive
```

Because Thread A voluntarily shares the CPU.

---

# Preemptive Scheduling

Now let's look at preemptive threads.

Priority

```text
0

1

2

3

4
```

These threads can be interrupted.

---

Example

Thread A

Priority

```text
5
```

Running.

Suddenly

Thread B

Priority

```text
2
```

becomes Ready.

Immediately

```text
Thread A

↓

Context Switch

↓

Thread B
```

Thread A doesn't get to "finish its work" first. It is paused, and its context is saved.

---

# Experiment 2 – Preemption

Thread A

Priority

```text
5
```

```c
while (1)
{
    printk("Low Priority\n");

    for (volatile int i=0;i<1000000;i++);
}
```

Thread B

Priority

```text
2
```

```c
while (1)
{
    printk("High Priority");

    k_sleep(K_SECONDS(2));
}
```

Observe

```text
Low Priority
Low Priority
Low Priority

↓

High Priority

↓

Low Priority
Low Priority
```

As soon as the high-priority thread wakes up, the scheduler switches to it.

---

# Context Switching

When preemption happens,

Zephyr saves

```text
Registers

Program Counter

Stack Pointer
```

Then loads

```text
Registers

Program Counter

Stack Pointer
```

of the next thread.

The paused thread later resumes **exactly where it stopped**.

---

# When should we use Cooperative Threads?

Examples:

### Device Driver

```text
SPI Driver

I2C Driver

UART Driver
```

Drivers often execute short, predictable code.

They don't want to be interrupted in the middle of a critical sequence.

---

### Critical Hardware Initialization

```text
Clock Setup

PLL Setup

Flash Initialization
```

Interrupting these operations at the wrong moment can be problematic.

---

### Small Atomic Operations

If a task finishes very quickly, using a cooperative thread can avoid unnecessary preemption.

---

# When should we use Preemptive Threads?

Examples:

```text
MQTT

Wi-Fi

Bluetooth

Sensor Reading

LCD

GUI

Filesystem
```

These are normal application tasks.

They should allow more important work to interrupt them.

---

# Comparison

| Feature                                         | Cooperative                 | Preemptive                       |
| ----------------------------------------------- | --------------------------- | -------------------------------- |
| Priority Range                                  | Negative                    | Zero and positive                |
| Interrupted by another thread?                  | No                          | Yes, by a higher-priority thread |
| Must call `k_yield()`/`k_sleep()` to share CPU? | Yes                         | No                               |
| Typical Use                                     | Critical kernel/driver work | Regular application tasks        |

---

# Real Project Example

Think about your **Aura IoT Platform**.

| Thread                     | Type        | Priority |
| -------------------------- | ----------- | -------- |
| Sensor Sampling            | Preemptive  | 2        |
| MQTT Publish               | Preemptive  | 4        |
| OLED Update                | Preemptive  | 5        |
| LED Blink                  | Preemptive  | 7        |
| Early Board Initialization | Cooperative | -1       |

Notice that most application code is preemptive. Cooperative threads are typically reserved for specialized situations.

---

# Challenge

Create:

* **One cooperative thread** (priority `-1`) that prints `"COOP"` and calls `k_yield()` each loop.
* **Two preemptive threads** (priorities `2` and `4`) that print `"P2"` and `"P4"` with a short `k_sleep(K_MSEC(500))`.

Watch how the output changes if you:

1. Remove `k_yield()` from the cooperative thread.
2. Add `k_sleep(K_MSEC(100))` to the cooperative thread instead.
3. Change the preemptive thread priorities.

These experiments will make the scheduling behavior much clearer than reading documentation alone.

---

# Next Lesson – Time Slicing

You've probably wondered:

> "If Thread A and Thread B both have **priority 3**, and neither blocks very often, how do they both get CPU time?"

That's exactly what **time slicing** solves.

In the next lesson, you'll learn:

* How Zephyr rotates equal-priority preemptive threads.
* How to enable and configure time slicing.
* Why cooperative threads are **not** time-sliced.
* Practical experiments to observe round-robin scheduling in action.

# Lesson 6 – Time Slicing (Round Robin Scheduling)

## First, let's understand the problem.

Suppose you have two threads.

```text
Thread A  Priority = 3
Thread B  Priority = 3
```

Both are ready.

Question:

> **Who should run?**

The scheduler says:

> "Both have the same priority."

Suppose it starts Thread A.

```text
CPU
 ↓
Thread A
```

Now imagine Thread A never sleeps.

```c
while (1)
{
    printk("A");
}
```

Then Thread B will never execute.

That is unfair.

---

# The Solution: Time Slicing

The scheduler gives each thread a **small amount of CPU time**, called a **time slice**.

Example:

```
Time Slice = 100 ms
```

Timeline:

```text
0ms       100ms      200ms      300ms

|----A----|----B----|----A----|----B----|
```

After 100 ms:

* Thread A's slice ends.
* Zephyr automatically performs a `k_yield()`.
* Thread B gets the CPU.

---

# Real-Life Example

Imagine two students sharing one computer.

Without time slicing:

```text
Student A
Uses computer forever.

Student B
Waits forever.
```

With time slicing:

```text
5 Minutes → Student A

5 Minutes → Student B

5 Minutes → Student A

5 Minutes → Student B
```

Everyone gets a turn.

---

# When does Time Slicing work?

**Three conditions must be true:**

### 1. Same Priority

```
Thread A → Priority 3
Thread B → Priority 3
```

✅ Works

---

### Different Priorities

```
Thread A → Priority 1
Thread B → Priority 5
```

❌ No time slicing.

Higher priority wins.

---

### 2. Threads must be Preemptive

```
Priority

-1
-2
```

❌ Cooperative

No time slicing.

---

```
0
1
2
3
```

✅ Preemptive

Time slicing works.

---

### 3. Time Slicing must be enabled

In `prj.conf`

```ini
CONFIG_TIMESLICING=y
CONFIG_TIMESLICE_SIZE=10
```

Here,

```
10
```

means **10 system ticks**, **not necessarily 10 milliseconds**. The actual duration depends on the system tick rate (`CONFIG_SYS_CLOCK_TICKS_PER_SEC`).

---

# How does Zephyr implement it?

Suppose

```
A Priority 2

B Priority 2

C Priority 2
```

Initially

```
Ready Queue

A

B

C
```

Scheduler picks

```
A
```

After one time slice

```
A

↓

Back of Queue

↓

B

↓

C

↓

A
```

Execution becomes

```
A

↓

B

↓

C

↓

A

↓

B

↓

C
```

This is called **Round Robin Scheduling**.

---

# What happens internally?

Suppose

```
Time Slice = 20 ms
```

Zephyr starts a timer.

```
20 ms

↓

Interrupt

↓

Scheduler

↓

Implicit k_yield()
```

Notice:

Your code never calls

```c
k_yield();
```

Zephyr does it automatically when the time slice expires.

---

# Experiment 1 – Without Time Slicing

Create

Thread A

```c
while (1)
{
    printk("AAAA ");
}
```

Thread B

```c
while (1)
{
    printk("BBBB ");
}
```

Both

```
Priority = 3
```

If time slicing is disabled, one thread may dominate the CPU (depending on configuration and execution path).

---

# Experiment 2 – Enable Time Slicing

In `prj.conf`

```ini
CONFIG_TIMESLICING=y
CONFIG_TIMESLICE_SIZE=10
```

Run the same code.

Now you'll observe both threads getting CPU time.

Typical output might look like:

```
AAAA AAAA AAAA

BBBB BBBB BBBB

AAAA AAAA

BBBB BBBB
```

The exact switching point varies because it depends on the tick rate and how long each `printk()` takes.

---

# Important Rule

Time slicing **does not ignore priorities**.

Example

```
Thread A Priority 1

Thread B Priority 5
```

Result

```
Thread A

↓

Thread A

↓

Thread A
```

Thread B only runs when Thread A blocks, sleeps, yields, or otherwise becomes not ready.

---

# Another Example

```
Thread A Priority 3

Thread B Priority 3

Thread C Priority 5
```

Time slicing happens only between

```
A

B
```

Thread C waits because it has a lower priority.

---

# Global Time Slice

You can configure it at runtime.

```c
k_sched_time_slice_set(slice_ticks, priority_limit);
```

Example:

```c
k_sched_time_slice_set(20, 5);
```

Meaning:

* Time slice = 20 ticks.
* Threads with priority **5 and lower urgency** (numerically **5 or greater**) are time-sliced.
* Higher-priority threads (numerically smaller than 5) are exempt.

---

# Per-Thread Time Slice

Zephyr also supports

```c
k_thread_time_slice_set(...)
```

Only that specific thread gets its own slice.

This is useful when one thread needs special CPU limits.

---

# Real Project Example

Your **Aura IoT Platform**:

```
Sensor Thread      Priority 2

MQTT Thread        Priority 4

OLED Thread        Priority 4

Logger Thread      Priority 4
```

What happens?

```
Sensor
```

always runs first when ready because it has a higher priority.

Among

```
MQTT

OLED

Logger
```

Zephyr rotates them using time slicing because they share the same priority.

---

# Time Slicing vs `k_yield()`

### `k_yield()`

You decide when to share the CPU.

```c
while (1)
{
    work();

    k_yield();
}
```

---

### Time Slicing

Zephyr decides automatically.

```c
while (1)
{
    work();
}
```

After the configured time slice expires, the scheduler yields on your behalf.

---

# Summary

```
Higher Priority
        │
        ▼
Runs First
        │
        ▼
Same Priority?
        │
     Yes ▼ No
        │
Time Slicing (if enabled)
        │
        ▼
Round Robin Execution
```

---

# Experiment Challenge

Create **three preemptive threads**:

| Thread | Priority |
| ------ | -------- |
| A      | 3        |
| B      | 3        |
| C      | 3        |

Each thread should:

```c
while (1)
{
    printk("A\n");   // B or C in the other threads
}
```

Then:

1. Run with `CONFIG_TIMESLICING=n` (or without enabling it) and observe the behavior.
2. Enable:

   ```ini
   CONFIG_TIMESLICING=y
   CONFIG_TIMESLICE_SIZE=5
   ```
3. Change `CONFIG_TIMESLICE_SIZE` to `50` and compare how often the scheduler switches between threads.

This experiment makes the effect of time slicing very easy to see.

---

## Next Lesson – Scheduler Lock (`k_sched_lock()` / `k_sched_unlock()`)

You'll learn:

* Why sometimes you **don't want to be preempted**.
* How to protect a short critical section **without changing thread priority**.
* The difference between **scheduler locking**, **interrupt locking (`irq_lock()`)**, and **mutexes**.
* Common mistakes that can freeze an RTOS by holding the scheduler lock too long.

This lesson is especially useful when writing drivers and timing-sensitive embedded code.
Perfect. Now we're entering a topic that every embedded engineer must understand.

> **Scheduler Lock ≠ Interrupt Lock ≠ Mutex**

Many beginners confuse these three. After this lesson, you won't.

---

# Lesson 7 – Scheduler Lock (`k_sched_lock()` / `k_sched_unlock()`) && 8 

## Why do we need Scheduler Lock?

Imagine you're writing to an LCD.

```text
Thread A

↓

Write Line 1

↓

Write Line 2
```

Suppose after writing Line 1...

```text
LCD

Hello
_____
```

A higher-priority thread interrupts.

```text
Scheduler

↓

Thread B runs
```

Thread B also writes to the LCD.

```text
LCD

ERROR
_____
```

Then Thread A resumes.

```text
LCD

ERROR
World
```

Now the display is corrupted.

---

## Solution

Tell the scheduler:

> **"Don't switch to another thread until I finish this small critical section."**

That's exactly what `k_sched_lock()` does.

---

# Basic Usage

```c
k_sched_lock();

/* Critical section */

k_sched_unlock();
```

Between these two calls, **the current preemptive thread behaves like a cooperative thread**.

---

# What actually happens?

Suppose

```text
Thread A Priority = 5
```

Running...

Suddenly

```text
Thread B Priority = 1
```

becomes Ready.

Normally

```text
A

↓

Scheduler

↓

B runs
```

With

```c
k_sched_lock();
```

the scheduler **does not preempt Thread A**.

Instead:

```text
Thread A
Runs...
Runs...
Runs...

↓

k_sched_unlock()

↓

Scheduler notices Thread B

↓

Thread B runs
```

---

# Important

Scheduler lock **does NOT disable interrupts**.

Example

```text
Thread A

↓

k_sched_lock()

↓

Interrupt occurs

↓

ISR executes

↓

Return to Thread A
```

Interrupts still happen.

Only **thread switching is delayed**.

---

# Experiment 1

Thread A

Priority 5

```c
while (1)
{
    k_sched_lock();

    printk("Start A\n");

    for (volatile int i = 0; i < 5000000; i++) {
    }

    printk("End A\n");

    k_sched_unlock();

    k_sleep(K_SECONDS(1));
}
```

Thread B

Priority 2

```c
while (1)
{
    printk("Thread B\n");

    k_sleep(K_MSEC(500));
}
```

### Observe

Without the scheduler lock, Thread B can interrupt Thread A.

With the scheduler lock, Thread A finishes its critical section before Thread B gets CPU time.

---

# Visual Timeline

Without lock

```text
Thread A

Start

↓

Thread B

↓

Thread A

End
```

Output

```text
Start A

Thread B

End A
```

---

With lock

```text
Thread A

Start

↓

End

↓

Thread B
```

Output

```text
Start A

End A

Thread B
```

---

# Common Mistake

Never do this:

```c
k_sched_lock();

while (1)
{
}
```

What happens?

```text
Scheduler

↓

Never gets control

↓

Other threads starve
```

Your system appears to hang.

Always unlock as soon as possible.

---

# Scheduler Lock vs Mutex

Many people think they are the same.

They are not.

## Scheduler Lock

```text
Purpose

Prevent thread preemption
```

Example

```c
k_sched_lock();

/* Small critical operation */

k_sched_unlock();
```

---

## Mutex

```text
Purpose

Protect shared data
```

Example

```c
k_mutex_lock(&my_mutex, K_FOREVER);

shared_counter++;

k_mutex_unlock(&my_mutex);
```

The mutex allows **other unrelated threads** to continue running.

Only threads needing the same resource must wait.

---

# Scheduler Lock vs Interrupt Lock

This is extremely important.

## Scheduler Lock

```text
Blocks

Thread switching
```

Interrupts?

```text
YES

Interrupts still execute.
```

---

## irq_lock()

```c
unsigned int key = irq_lock();

/* Critical code */

irq_unlock(key);
```

Interrupts?

```text
NO

Interrupts cannot execute.
```

Even the SysTick interrupt is delayed until interrupts are unlocked.

Use this only for **very short** hardware-critical sections.

---

# Comparison

| Feature                   | `k_sched_lock()`           | `irq_lock()`                      | Mutex                  |
| ------------------------- | -------------------------- | --------------------------------- | ---------------------- |
| Prevents thread switching | ✅                          | ✅ (because interrupts are off)    | ❌                      |
| Disables interrupts       | ❌                          | ✅                                 | ❌                      |
| Protects shared resource  | ❌                          | ❌                                 | ✅                      |
| Typical use               | Short non-preemptible code | Very short hardware-critical code | Shared data structures |

---

# Real Embedded Examples

### Example 1 – LCD Update

```c
k_sched_lock();

lcd_set_cursor(0, 0);
lcd_print("Temperature");

k_sched_unlock();
```

Keep the update together without being preempted.

---

### Example 2 – SPI Transaction

```c
k_sched_lock();

spi_write(...);
spi_read(...);

k_sched_unlock();
```

Useful if you need the whole sequence to run without another thread interrupting it.

---

### Example 3 – Shared Buffer

Wrong:

```c
k_sched_lock();

buffer[index++] = value;

k_sched_unlock();
```

Better:

```c
k_mutex_lock(&buffer_mutex, K_FOREVER);

buffer[index++] = value;

k_mutex_unlock(&buffer_mutex);
```

The mutex expresses your intent more clearly and scales better.

---

# Experiment 2

Create:

Thread A

Priority 5

```c
while (1)
{
    printk("A Start\n");

    for (volatile int i = 0; i < 10000000; i++) {
    }

    printk("A End\n");
}
```

Thread B

Priority 2

```c
while (1)
{
    printk("B Running\n");

    k_sleep(K_SECONDS(1));
}
```

### Try three versions

1. **No scheduler lock**
2. **With `k_sched_lock()`**
3. **With `irq_lock()`** (only around a very short section)

Compare the output and think about **why** each behaves differently.

---

# Key Takeaways

* `k_sched_lock()` prevents **thread preemption**, but **interrupts still run**.
* `irq_lock()` prevents **interrupts** (and therefore scheduler timer interrupts too), so use it sparingly.
* A **mutex** protects shared resources between threads; it is not a scheduler control mechanism.
* Keep locked sections **short** to avoid hurting system responsiveness.

---
Yes! 👍 Good catch.

I accidentally swapped **Context Switching** and **CPU Idle**. Your roadmap is the correct order.

```text
✅ Lesson 1  Why do we need a scheduler?
✅ Lesson 2  What is a thread?
✅ Lesson 3  Thread States
✅ Lesson 4  Priority Scheduling
✅ Lesson 5  Cooperative Scheduling
✅ Lesson 6  Preemptive Scheduling
✅ Lesson 7  Time Slicing
✅ Lesson 8  Scheduler Lock

➡ Lesson 9  CPU Idle
➡ Lesson 10 Context Switching
➡ Lesson 11 Advanced Scheduler Options
```

---

# Lesson 9 – CPU Idle

This lesson is not about **threads**.

It is about **what the CPU does when there is absolutely nothing to execute.**

---

# First Question

Imagine your program.

```text
Thread A

↓

k_sleep(5 sec)
```

Thread B

```text
↓

k_sleep(3 sec)
```

Thread C

```text
↓

Waiting on semaphore
```

Question:

**What should the CPU do now?**

Options:

```text
1. Keep executing useless instructions forever.

2. Go to sleep and save power.
```

Obviously,

```text
Go to sleep.
```

This is called

# CPU Idle

---

# What is CPU Idle?

CPU Idle means

> **"There is no useful work to do, so stop executing instructions until an interrupt wakes me up."**

Instead of

```text
CPU

↓

while(1)
{
}
```

which wastes power,

the processor enters a **low-power mode**.

---

# Who normally calls `k_cpu_idle()`?

Most beginners think

> "My application should call it."

Actually...

**No.**

Normally, **Zephyr's Idle Thread** calls it automatically.

You don't have to do anything.

---

# What is the Idle Thread?

When Zephyr boots, it creates a special thread.

```text
High Priority Threads

↓

Normal Threads

↓

Low Priority Threads

↓

Idle Thread
```

The Idle Thread has one job:

```text
If nobody is ready,

↓

Sleep the CPU.
```

---

# Visual

Suppose

```text
Sensor Thread

↓

Sleeping
```

MQTT

```text
↓

Waiting
```

LCD

```text
↓

Sleeping
```

Ready Queue

```text
Empty
```

Scheduler says

```text
Nobody is Ready

↓

Run Idle Thread

↓

Idle Thread calls

k_cpu_idle();
```

CPU enters low-power mode.

---

# How does the CPU wake up?

Suppose after 2 seconds

```text
SysTick Interrupt
```

or

```text
GPIO Interrupt
```

or

```text
UART Interrupt
```

occurs.

The interrupt wakes the CPU.

Example:

```text
CPU Sleeping

↓

GPIO Interrupt

↓

CPU wakes

↓

ISR executes

↓

Scheduler checks Ready Queue

↓

Runs next thread
```

---

# Experiment 1

Create one thread.

```c
while (1)
{
    printk("Working\n");

    k_sleep(K_SECONDS(5));
}
```

During those 5 seconds:

```text
Your Thread

↓

Sleeping
```

Scheduler

```text
↓

Idle Thread
```

Idle Thread

```text
↓

k_cpu_idle()
```

The CPU stays in low-power mode until the sleep timer expires.

---

# Why not Busy Wait?

Suppose you want to wait 5 seconds.

Method 1

```c
k_sleep(K_SECONDS(5));
```

CPU

```text
↓

Other threads execute

↓

Eventually Idle

↓

Power Saved
```

---

Method 2

```c
k_busy_wait(5000000);
```

CPU

```text
Busy

Busy

Busy

Busy
```

Power consumption stays high.

No opportunity for CPU sleep.

---

# `k_sleep()` vs `k_cpu_idle()`

Many beginners confuse these.

## `k_sleep()`

```text
Current thread sleeps.
```

Example

```c
k_sleep(K_SECONDS(2));
```

Only **your thread** sleeps.

The CPU may continue running other threads.

---

## `k_cpu_idle()`

```text
Entire CPU sleeps.
```

Only possible when there is no runnable work (or in special application designs).

---

# When should we call `k_cpu_idle()` ourselves?

Almost never.

Normally:

```text
Scheduler

↓

Idle Thread

↓

k_cpu_idle()
```

Automatic.

---

You call it only in **special embedded applications** where your thread itself is acting like the idle loop.

Example from the documentation:

```c
for (;;)
{
    if (event_available())
    {
        process_event();
    }

    k_cpu_idle();
}
```

This pattern is uncommon in normal Zephyr applications.

---

# What is `k_cpu_atomic_idle()`?

Suppose

```text
Check Semaphore

↓

Not available

↓

CPU Idle
```

Problem:

An interrupt might occur **between** checking the semaphore and entering idle.

```text
Check Semaphore

↓

Interrupt occurs

↓

Semaphore becomes available

↓

CPU goes Idle anyway
```

Now the CPU sleeps even though work is ready.

That's a race condition.

---

Solution

```c
k_cpu_atomic_idle();
```

It makes

```text
Interrupt Unlock

+

CPU Idle
```

happen as one atomic operation.

No race condition.

---

# Real IoT Example

Your **Aura IoT Platform**

Threads

```text
Temperature

MQTT

OLED

Logger
```

Temperature

```text
↓

Sleep 2 sec
```

MQTT

```text
↓

Waiting
```

OLED

```text
↓

Sleep
```

Logger

```text
↓

Sleep
```

Ready Queue

```text
Empty
```

Scheduler runs

```text
Idle Thread
```

Idle Thread

```c
k_cpu_idle();
```

Current drops because the MCU enters a low-power state.

After 2 seconds:

```text
Timer Interrupt

↓

Temperature Thread Ready

↓

Wake CPU

↓

Scheduler

↓

Temperature Thread
```

---

# Experiment 2 (Power Observation)

Write one thread:

```c
while (1)
{
    printk("LED ON\n");

    gpio_pin_toggle_dt(&led);

    k_sleep(K_SECONDS(2));
}
```

Observe:

* During the `k_sleep()`, your thread is asleep.
* If no other threads are runnable, the Idle Thread runs and the CPU can enter a low-power state.
* On boards that support power measurement, you can often observe lower current consumption during this period.

---

# Summary

| API                   | Purpose                                       |
| --------------------- | --------------------------------------------- |
| `k_sleep()`           | Sleep the current thread.                     |
| `k_busy_wait()`       | Delay while keeping the CPU busy.             |
| `k_cpu_idle()`        | Put the CPU into a low-power idle state.      |
| `k_cpu_atomic_idle()` | Safely idle the CPU without a race condition. |

---

# What you've learned so far

```text
Scheduler
│
├── Thread Creation ✅
├── Thread States ✅
├── Priority Scheduling ✅
├── Cooperative Scheduling ✅
├── Preemptive Scheduling ✅
├── Time Slicing ✅
├── Scheduler Lock ✅
└── CPU Idle ✅
```

---


# Next Lesson – Context Switching (The Magic Behind Scheduling)

This is where you'll finally see **how Zephyr pauses one thread and resumes another**.

We'll cover:

* What CPU registers are saved.
* What the Program Counter (PC) and Stack Pointer (SP) are.
* Why each thread needs its own stack.
* How the scheduler restores a thread so it continues from the exact instruction where it stopped.
* Measuring context switches with a live Zephyr experiment.

This lesson explains the mechanism that makes multitasking possible.
Excellent. 🔥

This is the **core of every RTOS**. If someone asks:

> **"How does multitasking actually work?"**

The answer is **Context Switching**.

---

# Lesson 10 – Context Switching

## First Question

Suppose you have two threads.

```text
Thread A

Thread B
```

There is only **one CPU**.

How can both threads appear to run simultaneously?

The answer is:

```text
Context Switching
```

---

# What is Context?

Suppose CPU is executing:

```c
int a = 10;
a++;
foo();
```

At this exact moment the CPU contains information like:

```text
PC (Program Counter)
SP (Stack Pointer)
R0
R1
R2
R3
...
```

This complete execution state is called the **Context**.

Think of it as the CPU's "current snapshot."

---

# What is Context Switching?

Suppose

```text
CPU

↓

Thread A
```

Now a higher-priority thread becomes ready.

Scheduler decides:

```text
Run Thread B
```

Before switching,

Zephyr saves Thread A's context.

Then it loads Thread B's context.

This is called

# Context Switching

---

# Real Life Example

Imagine you're writing notes.

Suddenly your phone rings.

You put a bookmark in your notebook.

Answer the phone.

After the call,

You return to the bookmark.

You continue exactly where you stopped.

That bookmark is exactly what Context Switching does.

---

# What gets saved?

For ARM Cortex-M (RP2040, STM32, nRF52, etc.)

Typically:

```text
Program Counter (PC)

Stack Pointer (SP)

Link Register (LR)

General Registers

xPSR
```

Zephyr saves these values into the thread's stack/TCB so execution can continue later.

---

# Visual

Initially

```text
CPU

↓

Thread A
```

Registers

```text
PC = 0x1000

SP = 0x20001000

R0 = 10

R1 = 20
```

Scheduler switches.

Before switching,

Zephyr stores

```text
Thread A

PC = 0x1000

SP = 0x20001000

R0 = 10

R1 = 20
```

inside Thread A's saved context.

---

Then Thread B

has

```text
PC = 0x4000

SP = 0x20002000

R0 = 100

R1 = 500
```

Scheduler loads these.

CPU becomes

```text
CPU

↓

Thread B
```

---

# Later...

Thread B sleeps.

Scheduler decides

```text
Resume Thread A
```

What happens?

Zephyr restores

```text
PC = 0x1000

SP = 0x20001000

R0 = 10

R1 = 20
```

Thread A continues from the **next instruction**.

It doesn't restart.

It continues exactly where it paused.

---

# Why does every thread need its own Stack?

Imagine

Thread A

```c
int x = 10;
```

Thread B

```c
int y = 20;
```

If both shared one stack,

```text
Thread A

↓

x = 10

↓

Thread B

↓

Overwrite x
```

Everything breaks.

Therefore

```text
RAM

+-------------------+
| Stack Thread A    |
+-------------------+

+-------------------+
| Stack Thread B    |
+-------------------+

+-------------------+
| Stack Thread C    |
+-------------------+
```

Every thread has its own stack.

The saved context is associated with that thread's stack.

---

# When does Context Switching happen?

Many events can trigger it.

### 1. Higher-priority thread becomes Ready

```text
Thread A Running

↓

Thread B Ready

↓

Context Switch
```

---

### 2. Thread sleeps

```c
k_sleep(K_SECONDS(1));
```

```text
Running

↓

Sleeping

↓

Context Switch
```

---

### 3. Thread waits

```c
k_sem_take(...)
```

```text
Running

↓

Waiting

↓

Context Switch
```

---

### 4. Thread yields

```c
k_yield();
```

```text
Running

↓

Ready

↓

Context Switch
```

---

### 5. Time Slice expires

```text
Thread A

↓

100 ms

↓

Context Switch

↓

Thread B
```

---

### 6. Interrupt wakes a higher-priority thread

```text
Thread A Running

↓

UART Interrupt

↓

ISR

↓

Semaphore Give

↓

Thread B Ready

↓

Context Switch
```

---

# What is the cost?

Context Switching is **not free**.

The CPU must:

```text
Save Registers

↓

Load Registers

↓

Update Stack Pointer

↓

Update Scheduler

↓

Resume Thread
```

This takes CPU cycles.

That's why:

* Too many threads
* Too many unnecessary context switches

can reduce performance.

---

# Experiment 1

Create two threads.

Thread A

```c
while (1)
{
    printk("A\n");

    k_sleep(K_SECONDS(1));
}
```

Thread B

```c
while (1)
{
    printk("B\n");

    k_sleep(K_SECONDS(1));
}
```

Observe

```text
A

↓

Context Switch

↓

B

↓

Context Switch

↓

A
```

Every change of thread is a context switch.

---

# Experiment 2

Thread A

Priority 5

```c
while (1)
{
    printk("LOW\n");

    for (volatile int i = 0; i < 1000000; i++);
}
```

Thread B

Priority 2

```c
while (1)
{
    printk("HIGH\n");

    k_sleep(K_SECONDS(2));
}
```

Observe

```text
LOW
LOW
LOW

↓

HIGH

↓

LOW
LOW
```

Every time HIGH appears,

a context switch has occurred.

---

# Does ISR have a Context?

Yes.

Suppose

```text
Thread A Running

↓

GPIO Interrupt
```

CPU first saves Thread A's context automatically (hardware assists on Cortex-M).

```text
Thread A Context Saved

↓

ISR Executes
```

When ISR finishes,

Scheduler decides:

* Resume Thread A?
* Or run another Ready thread?

If another higher-priority thread is ready,

```text
ISR

↓

Context Switch

↓

Thread B
```

Thread A resumes later.

---

# Complete Flow

```text
Thread A Running
        │
        ▼
Event Occurs
(k_sleep / k_yield / ISR / Higher Priority Ready)
        │
        ▼
Scheduler Runs
        │
        ▼
Save Thread A Context
        │
        ▼
Load Thread B Context
        │
        ▼
Thread B Runs
```

---

# Summary

| Concept        | Meaning                                                           |
| -------------- | ----------------------------------------------------------------- |
| Context        | CPU state (PC, SP, registers, etc.) of a thread                   |
| Context Switch | Save one thread's context and restore another's                   |
| Why?           | To let multiple threads share one CPU                             |
| Triggered By   | Sleep, yield, wait, interrupt, time slice, higher-priority thread |
| Cost           | CPU cycles (not free)                                             |

---

# 🎯 Congratulations!

You have now completed the **core scheduler concepts**:

```text
✅ Lesson 1  Why Scheduler
✅ Lesson 2  Thread
✅ Lesson 3  Thread States
✅ Lesson 4  Priority Scheduling
✅ Lesson 5  Cooperative Scheduling
✅ Lesson 6  Preemptive Scheduling
✅ Lesson 7  Time Slicing
✅ Lesson 8  Scheduler Lock
✅ Lesson 9  CPU Idle
✅ Lesson 10 Context Switching
```

Only one lesson remains:

> **Lesson 11 – Advanced Scheduler Options**

There you'll learn:

* `CONFIG_SCHED_SIMPLE`
* `CONFIG_SCHED_SCALABLE`
* `CONFIG_SCHED_MULTIQ`
* `CONFIG_WAITQ_SIMPLE`
* `CONFIG_WAITQ_SCALABLE`
* Earliest Deadline First (EDF) Scheduling (`CONFIG_SCHED_DEADLINE`)
* Which scheduler backend to choose for real projects and why.

After that, you'll have covered the entire Zephyr scheduler subsystem from fundamentals to advanced configuration.# Zephyr-Kernal
