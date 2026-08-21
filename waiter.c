#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/sem.h>
#include <sys/wait.h>
#include <time.h>
#include <errno.h>
#include <string.h>

#define SHM_SIZE 2000
#define TIME_SCALE_MS 100 // 100ms = 1 minute in simulation

// Define offsets in shared memory
#define TIME_OFFSET 0
#define EMPTY_TABLES_OFFSET 1
#define WAITER_NUM_OFFSET 2
#define PENDING_ORDERS_OFFSET 3

// Define offsets for waiter queues in shared memory
#define WAITER_U_OFFSET 100
#define WAITER_V_OFFSET 300
#define WAITER_W_OFFSET 500
#define WAITER_X_OFFSET 700
#define WAITER_Y_OFFSET 900
#define COOK_QUEUE_OFFSET 1100

// Define offsets within each waiter's area
#define WAITER_FR_OFFSET 0
#define WAITER_PO_OFFSET 1
#define WAITER_QUEUE_FRONT_OFFSET 2
#define WAITER_QUEUE_BACK_OFFSET 3
#define WAITER_QUEUE_START_OFFSET 4

// Define semaphore indices
#define MUTEX_SEM 0
#define COOK_SEM 1
#define WAITER_U_SEM 2
#define WAITER_V_SEM 3
#define WAITER_W_SEM 4
#define WAITER_X_SEM 5
#define WAITER_Y_SEM 6
#define CUSTOMER_SEM_START 7

#define NUM_WAITERS 5

// Declare global variables
int shmid, semid;

// Function to get current time in human-readable format
void get_current_time(int sim_time, char *time_str) {
    int hours = 11 + sim_time / 60;
    int minutes = sim_time % 60;
    
    if (hours >= 12) {
        if (hours > 12) {
            sprintf(time_str, "[%02d:%02d pm]", hours - 12, minutes);
        } else {
            sprintf(time_str, "[%02d:%02d pm]", hours, minutes);
        }
    } else {
        sprintf(time_str, "[%02d:%02d am]", hours, minutes);
    }
}

// Function to simulate time passing
void simulate_time_passing(int *shm, int delay_minutes) {
    int curr_time;
    
    // Lock shared memory
    struct sembuf sem_lock = {MUTEX_SEM, -1, 0};
    semop(semid, &sem_lock, 1);
    
    // Get current time
    curr_time = shm[TIME_OFFSET];
    
    // Unlock shared memory
    struct sembuf sem_unlock = {MUTEX_SEM, 1, 0};
    semop(semid, &sem_unlock, 1);
    
    // Simulate passage of time
    usleep(delay_minutes * TIME_SCALE_MS * 1000);
    
    // Lock shared memory again
    semop(semid, &sem_lock, 1);
    
    // Update time if it hasn't been updated to a larger value
    if (shm[TIME_OFFSET] < curr_time + delay_minutes) {
        shm[TIME_OFFSET] = curr_time + delay_minutes;
    }
    
    // Unlock shared memory
    semop(semid, &sem_unlock, 1);
}

// Waiter process function
void wmain(int waiter_id) {
    int *shm;
    char time_str[20];
    char waiter_name = 'U' + waiter_id;
    int customer_id, count;
    int front, back;
    int waiter_offset = WAITER_U_OFFSET + 200 * waiter_id;
    int waiter_sem = WAITER_U_SEM + waiter_id;
    int keep_running = 1;
    
    // Attach to shared memory
    if ((shm = (int *)shmat(shmid, NULL, 0)) == (int *)-1) {
        perror("shmat failed");
        exit(1);
    }
    
    // Print ready message
    struct sembuf sem_lock = {MUTEX_SEM, -1, 0};
    semop(semid, &sem_lock, 1);
    
    get_current_time(shm[TIME_OFFSET], time_str);
    
    // Print indented based on waiter_id
    // for (int i = 0; i < waiter_id; i++) {
    //     printf("    ");
    // }
    printf("%s Waiter %c is ready\n", time_str, waiter_name);
    
    struct sembuf sem_unlock = {MUTEX_SEM, 1, 0};
    semop(semid, &sem_unlock, 1);
    
    // Main waiter loop
    while (keep_running) {
        // Wait to be woken up by a cook or a new customer
        struct sembuf sem_wait_waiter = {waiter_sem, -1, 0};
        semop(semid, &sem_wait_waiter, 1);
        
        // Lock shared memory
        semop(semid, &sem_lock, 1);
        
        // Check if it's after 3:00pm
        if (shm[TIME_OFFSET] >= 240) {
            // Check if there are pending orders in waiter's queue
            front = shm[waiter_offset + WAITER_QUEUE_FRONT_OFFSET];
            back = shm[waiter_offset + WAITER_QUEUE_BACK_OFFSET];
            
            if (front == back && shm[waiter_offset + WAITER_FR_OFFSET] == 0) {
                get_current_time(shm[TIME_OFFSET], time_str);
                // // Print indented based on waiter_id
                // for (int i = 0; i < waiter_id; i++) {
                //     printf("    ");
                // }
                printf("%s Waiter %c leaving (no more customer to serve)\n", time_str, waiter_name);
                
                semop(semid, &sem_unlock, 1);
                keep_running = 0;
                continue;
            }
        }
        
        // Check if food is ready (signal from cook)
        if (shm[waiter_offset + WAITER_FR_OFFSET] > 0) {
            // Get customer ID for which food is ready
            customer_id = shm[waiter_offset + WAITER_FR_OFFSET];
            shm[waiter_offset + WAITER_FR_OFFSET] = 0; // Reset FR field
            
            // Print serving message
            get_current_time(shm[TIME_OFFSET], time_str);
            // // Print indented based on waiter_id
            // for (int i = 0; i < waiter_id; i++) {
            //     printf("    ");
            // }
            printf("%s Waiter %c: Serving food to Customer %d\n", time_str, waiter_name, customer_id);
            
            // Signal customer that food is ready
            struct sembuf sem_signal_customer = {CUSTOMER_SEM_START + customer_id - 1, 1, 0};
            semop(semid, &sem_signal_customer, 1);
            
            semop(semid, &sem_unlock, 1);
        }
        // Check if new customer wants to place order
        else if (shm[waiter_offset + WAITER_PO_OFFSET] > 0) {
            // Decrement pending orders
            shm[waiter_offset + WAITER_PO_OFFSET]--;
            
            // Get customer details from waiter's queue
            front = shm[waiter_offset + WAITER_QUEUE_FRONT_OFFSET];
            customer_id = shm[waiter_offset + WAITER_QUEUE_START_OFFSET + front * 2];
            count = shm[waiter_offset + WAITER_QUEUE_START_OFFSET + front * 2 + 1];
            
            // Update front of queue
            shm[waiter_offset + WAITER_QUEUE_FRONT_OFFSET] = (front + 1) % 100;
            
            // Print placing order message
            get_current_time(shm[TIME_OFFSET], time_str);
            // // Print indented based on waiter_id
            // for (int i = 0; i < waiter_id; i++) {
            //     printf("    ");
            // }
            printf("%s Waiter %c: Placing order for Customer %d (count = %d)\n", 
                   time_str, waiter_name, customer_id, count);
            
            // Signal customer that order is being processed
            struct sembuf sem_signal_customer = {CUSTOMER_SEM_START + customer_id - 1, 1, 0};
            semop(semid, &sem_signal_customer, 1);
            
            // Add order to cook queue
            int back_cook = shm[COOK_QUEUE_OFFSET + 1];
            shm[COOK_QUEUE_OFFSET + 2 + back_cook * 3] = waiter_id;
            shm[COOK_QUEUE_OFFSET + 2 + back_cook * 3 + 1] = customer_id;
            shm[COOK_QUEUE_OFFSET + 2 + back_cook * 3 + 2] = count;
            shm[COOK_QUEUE_OFFSET + 1] = (back_cook + 1) % 200;
            shm[PENDING_ORDERS_OFFSET]++;
            
            // Signal cook
            struct sembuf sem_signal_cook = {COOK_SEM, 1, 0};
            semop(semid, &sem_signal_cook, 1);
            
            semop(semid, &sem_unlock, 1);
            
            // Taking order takes 1 minute
            simulate_time_passing(shm, 1);
        } else {
            semop(semid, &sem_unlock, 1);
        }
    }
    
    // Detach from shared memory
    if (shmdt(shm) == -1) {
        perror("shmdt failed");
        exit(1);
    }
    
    exit(0);
}

int main() {
    key_t key;
    pid_t pids[NUM_WAITERS];
    
    // Generate key
    if ((key = ftok(".", 'S')) == -1) {
        perror("ftok failed");
        exit(1);
    }
    
    // Get shared memory
    if ((shmid = shmget(key, SHM_SIZE * sizeof(int), 0666)) == -1) {
        perror("shmget failed");
        exit(1);
    }
    
    // Get semaphores
    if ((semid = semget(key, 7 + 200, 0666)) == -1) {
        perror("semget failed");
        exit(1);
    }
    
    // Fork waiters U, V, W, X, Y
    for (int i = 0; i < NUM_WAITERS; i++) {
        if ((pids[i] = fork()) < 0) {
            perror("Fork failed");
            exit(1);
        } else if (pids[i] == 0) {
            // Child process (waiter)
            wmain(i);
            exit(0);
        }
    }
    
    // Wait for all waiter processes to terminate
    for (int i = 0; i < NUM_WAITERS; i++) {
        waitpid(pids[i], NULL, 0);
    }
    
    return 0;
}