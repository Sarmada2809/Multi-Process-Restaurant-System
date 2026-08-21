# Multi-Process Restaurant System

A multi-process restaurant simulation implemented in C using System V shared memory and semaphores. The project models concurrent interactions between customers, waiters, and cooks while managing tables, order queues, food preparation, and delivery.

## Overview

The simulation represents a dine-in restaurant operating from 11:00 AM to 3:00 PM. Customer processes arrive based on the schedule in `customers.txt`, occupy available tables, place orders through waiters, and receive food prepared by cooks.

Shared memory maintains the restaurant state, while System V semaphores coordinate concurrent processes and protect shared resources.

## Features

- 200 customer processes generated from input data
- 5 waiter processes handling customer requests
- 2 cook processes preparing orders concurrently
- Shared-memory queues for waiter and cook communication
- Semaphore-based synchronization and mutual exclusion
- Circular queues for efficient order handling
- Dynamic table allocation and release
- Customer arrival, ordering, food preparation, delivery, and departure workflow
- Automatic cleanup of shared memory and semaphore resources

## Technologies

- C
- System V Shared Memory
- System V Semaphores
- Process Management using `fork()` and `waitpid()`
- Make and GCC

## System Architecture

```text
              200 Customer Processes
                       |
                       v
             +---------------------+
             |   Waiter Queues     |
             |  U  V  W  X  Y      |
             +----------+----------+
                        |
                        v
                 +-------------+
                 |  Cook Queue |
                 +------+------+
                        |
                 +------+------+
                 |             |
                 v             v
             +--------+    +--------+
             | Cook C |    | Cook D |
             +----+---+    +----+---+
                  |             |
                  +------+------+
                         |
                         v
                  Food Delivered
```

## Project Structure

| File | Description |
|------|-------------|
| `cook.c` | Creates and manages the two cook processes |
| `waiter.c` | Creates and manages the five waiter processes |
| `customer.c` | Creates customer processes and handles customer workflow |
| `gencustomers.c` | Generates customer arrival and order data |
| `customers.txt` | Contains customer ID, arrival time, and order count |
| `makefile` | Compilation, data generation, and cleanup commands |

## How It Works

### 1. Restaurant Initialization

The cook process initializes the shared-memory segment and System V semaphores. Shared memory maintains simulation time, available tables, waiter queues, the cook queue, and pending orders.

### 2. Customer Arrival

Customer information is read from `customers.txt`. A separate process is created for each customer using `fork()`.

Each customer checks whether the restaurant is open and whether a table is available. Customers are assigned to waiters using round-robin allocation.

### 3. Order Processing

The assigned waiter receives the customer's order through a shared queue, processes it, and places the order into the shared cook queue.

### 4. Food Preparation

One of the two cook processes retrieves the order and prepares the food. Preparation time is simulated based on the order size.

### 5. Food Delivery

Once the food is prepared, the cook signals the appropriate waiter. The waiter serves the food and notifies the corresponding customer.

### 6. Customer Departure

After eating, the customer leaves and releases the occupied table for future customers.

## Build and Run

### Compile the Project

    make

This creates the following executables:

    cook
    waiter
    customer

### Generate Customer Data

To generate or regenerate `customers.txt`:

    make db

This compiles `gencustomers.c` and generates the customer input data.

### Run the Simulation

Open three separate terminals in the project directory.

**Terminal 1 — Cook**

    ./cook

**Terminal 2 — Waiter**

    ./waiter

**Terminal 3 — Customer**

    ./customer

The three components communicate using System V shared memory and semaphores.

### Clean Executables

    make clean

## Synchronization

The system uses a shared mutex semaphore to protect critical sections involving shared restaurant state. Dedicated semaphores coordinate communication between cooks, waiters, and individual customers.

Shared memory stores:

- Simulation time
- Available tables
- Waiter assignments
- Pending orders
- Waiter queues
- Cook queue
- Food-ready status

This enables multiple independent processes to safely coordinate access to shared resources.

## Learning Outcomes

This project demonstrates practical concepts in:

- Process creation and management
- Inter-Process Communication (IPC)
- System V Shared Memory
- System V Semaphores
- Mutual exclusion
- Producer-consumer coordination
- Concurrent queue management
- Race-condition prevention
- Unix/Linux system programming

## Author

**Sarmada Alla**

Computer Science & Engineering  
IIT Kharagpur
