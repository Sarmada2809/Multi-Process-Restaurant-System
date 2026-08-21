# Multi-Process Restaurant System

A multi-process restaurant simulation implemented in **C** using **System V shared memory, semaphores, and process synchronization**. The system models concurrent interactions between customers, waiters, and cooks while managing tables, orders, food preparation, and delivery.

## Overview

The simulation represents a dine-in restaurant operating from **11:00 AM to 3:00 PM**. Customer processes arrive according to the data in `customers.txt`, occupy available tables, and place orders through one of five waiters.

Waiters process customer orders and forward them to the cook queue. Two independent cook processes prepare the food and notify the appropriate waiter when an order is ready. The waiter then serves the food to the corresponding customer.

The simulation uses shared memory for maintaining common restaurant state and System V semaphores to synchronize access between concurrent processes.

## System Architecture

```text
                    ┌──────────────┐
                    │   Customers  │
                    │ 200 Processes│
                    └──────┬───────┘
                           │
                           ▼
                 ┌──────────────────┐
                 │  Waiter Queues   │
                 │ U V W X Y        │
                 └────────┬─────────┘
                          │
                          ▼
                 ┌──────────────────┐
                 │    Cook Queue    │
                 └────────┬─────────┘
                          │
                    ┌─────┴─────┐
                    ▼           ▼
               ┌─────────┐ ┌─────────┐
               │ Cook C  │ │ Cook D  │
               └────┬────┘ └────┬────┘
                    │           │
                    └─────┬─────┘
                          ▼
                    Food Delivery
```

## Key Features

* **Multi-process architecture** using `fork()`
* **200 customer processes** generated from `customers.txt`
* **5 waiter processes**: U, V, W, X, and Y
* **2 cook processes**: C and D
* Shared memory for maintaining restaurant state and queues
* System V semaphores for process synchronization
* Mutex-based protection of shared resources
* Circular queues for waiter and cook order management
* Dynamic table allocation and release
* Simulated customer arrival and dining times
* Order placement, preparation, and food delivery workflow
* Automatic cleanup of shared memory and semaphore resources

## Technologies

* **Language:** C
* **Inter-Process Communication:** System V Shared Memory
* **Synchronization:** System V Semaphores
* **Process Management:** Unix/Linux `fork()` and `waitpid()`
* **Build Tool:** Make
* **Compiler:** GCC

## Project Structure

| File             | Description                                                      |
| ---------------- | ---------------------------------------------------------------- |
| `cook.c`         | Creates and manages the two cook processes                       |
| `waiter.c`       | Creates and manages the five waiter processes                    |
| `customer.c`     | Creates customer processes and handles customer workflow         |
| `gencustomers.c` | Generates customer arrival and order data                        |
| `customers.txt`  | Input data containing customer ID, arrival time, and order count |
| `makefile`       | Compilation, data generation, and cleanup commands               |

## How It Works

### 1. Restaurant Initialization

The restaurant creates a shared-memory segment and initializes the required System V semaphores. The initial state includes **10 available tables**, five waiter queues, and a shared cook queue.

### 2. Customer Arrival

Customer information is read from `customers.txt`. A separate process is created for each customer using `fork()`.

Each customer checks whether the restaurant is still open and whether a table is available. If a table is available, the customer is assigned to a waiter using round-robin allocation.

### 3. Order Processing

The assigned waiter receives the customer's order through a shared queue, places the order into the cook queue, and signals an available cook.

### 4. Food Preparation

One of the two cook processes retrieves the order and prepares the food. Preparation time is simulated based on the number of people in the order.

### 5. Food Delivery

After preparation, the cook signals the appropriate waiter. The waiter serves the food and signals the corresponding customer.

### 6. Customer Departure

After eating, the customer releases the table, making it available for another customer.

## Building and Running

### Compile the Project

Run:

```bash
make
```

This builds:

```text
cook
waiter
customer
```

### Generate Customer Data

To regenerate `customers.txt`:

```bash
make db
```

This compiles `gencustomers.c` and generates customer data.

### Run the Simulation

Start the restaurant components in separate terminals:

```bash
./cook
```

```bash
./waiter
```

```bash
./customer
```

The processes communicate through the shared memory and semaphore resources created by the restaurant system.

### Clean Compiled Files

Run:

```bash
make clean
```

This removes the generated executables.

## Synchronization

The project uses a shared mutex semaphore to protect critical sections involving shared restaurant state. Additional semaphores coordinate communication between cooks, waiters, and individual customers.

Shared memory stores information such as:

* Simulation time
* Available tables
* Waiter assignment
* Pending orders
* Waiter queues
* Cook queue
* Food-ready status

This allows multiple independent processes to safely coordinate without relying on threads or network communication.

## Learning Outcomes

This project demonstrates practical concepts in:

* Operating Systems
* Process creation and management
* Inter-Process Communication
* Shared memory
* Semaphores and mutual exclusion
* Producer-consumer synchronization
* Concurrent queue management
* Race-condition prevention
* Unix/Linux system programming

## Author

**Sarmada Alla**

Computer Science & Engineering
IIT Kharagpur
