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

// Cook process function
void cmain(int cook_id) {
    int *shm;
    char time_str[20];
    char cook_name = (cook_id == 0) ? 'C' : 'D';
    int waiter_id, customer_id, count;
    int front, back;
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
    if (cook_id == 0) {
        printf("%s Cook %c is ready\n", time_str, cook_name);
    } else {
        printf("%s     Cook %c is ready\n", time_str, cook_name);
    }
    
    struct sembuf sem_unlock = {MUTEX_SEM, 1, 0};
    semop(semid, &sem_unlock, 1);
    
    // Main cook loop
    while (keep_running) {
        // Wait for cooking request
        struct sembuf sem_wait_cook = {COOK_SEM, -1, 0};
        semop(semid, &sem_wait_cook, 1);
        
        // Lock shared memory
        semop(semid, &sem_lock, 1);
        
        // Check if it's after 3:00pm (240 minutes after 11:00am)
        if (shm[TIME_OFFSET] >= 240) {
            front = shm[COOK_QUEUE_OFFSET];
            back = shm[COOK_QUEUE_OFFSET + 1];
            
            // If queue is empty or this is the last cook and no pending orders, break the loop
            if (front == back) {
                // Last cook should signal all waiters to terminate
                if (cook_id == 1) {
                    for (int i = 0; i < NUM_WAITERS; i++) {
                        struct sembuf sem_signal_waiter = {WAITER_U_SEM + i, 1, 0};
                        semop(semid, &sem_signal_waiter, 1);
                    }
                }
                
                get_current_time(shm[TIME_OFFSET], time_str);
                if (cook_id == 0) {
                    printf("%s Cook %c: Leaving\n", time_str, cook_name);
                } else {
                    printf("%s Cook %c: Leaving\n", time_str, cook_name);
                }
                
                semop(semid, &sem_unlock, 1);
                keep_running = 0;
                continue;
            }
        }
        
        // Read cooking request from queue
        front = shm[COOK_QUEUE_OFFSET];
        back = shm[COOK_QUEUE_OFFSET + 1];
        
        if (front != back) {
            // Get request details
            waiter_id = shm[COOK_QUEUE_OFFSET + 2 + front * 3];
            customer_id = shm[COOK_QUEUE_OFFSET + 2 + front * 3 + 1];
            count = shm[COOK_QUEUE_OFFSET + 2 + front * 3 + 2];
            
            // Update front of queue
            shm[COOK_QUEUE_OFFSET] = (front + 1) % 200;
            shm[PENDING_ORDERS_OFFSET]--;
            
            // Print preparing message
            get_current_time(shm[TIME_OFFSET], time_str);
            
            char waiter_name = 'U' + waiter_id;
            if (cook_id == 0) {
                printf("%s Cook %c: Preparing order (Waiter %c, Customer %d, Count %d)\n", 
                       time_str, cook_name, waiter_name, customer_id, count);
            } else {
                printf("%s     Cook %c: Preparing order (Waiter %c, Customer %d, Count %d)\n", 
                       time_str, cook_name, waiter_name, customer_id, count);
            }
            
            semop(semid, &sem_unlock, 1);
            
            // Prepare food (5 minutes per person)
            simulate_time_passing(shm, 5 * count);
            
            // Lock shared memory again
            semop(semid, &sem_lock, 1);
            
            // Update waiter's FR field with customer_id to indicate food ready
            int waiter_offset = WAITER_U_OFFSET + 200 * waiter_id;
            shm[waiter_offset + WAITER_FR_OFFSET] = customer_id;
            
            // Print prepared message
            get_current_time(shm[TIME_OFFSET], time_str);
            if (cook_id == 0) {
                printf("%s Cook %c: Prepared order (Waiter %c, Customer %d, Count %d)\n", 
                       time_str, cook_name, waiter_name, customer_id, count);
            } else {
                printf("%s     Cook %c: Prepared order (Waiter %c, Customer %d, Count %d)\n", 
                       time_str, cook_name, waiter_name, customer_id, count);
            }
            
            // Signal waiter
            struct sembuf sem_signal_waiter = {WAITER_U_SEM + waiter_id, 1, 0};
            semop(semid, &sem_signal_waiter, 1);
            
            semop(semid, &sem_unlock, 1);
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
    pid_t pid_c, pid_d;
    
    // Generate key
    if ((key = ftok(".", 'S')) == -1) {
        perror("ftok failed");
        exit(1);
    }
    
    // Create shared memory
    if ((shmid = shmget(key, SHM_SIZE * sizeof(int), IPC_CREAT | 0666)) == -1) {
        perror("shmget failed");
        exit(1);
    }
    
    // Create semaphores (1 mutex, 1 cook, 5 waiters, up to 200 customers)
    if ((semid = semget(key, 7 + 200, IPC_CREAT | 0666)) == -1) {
        perror("semget failed");
        exit(1);
    }
    
    // Initialize semaphores
    if (semctl(semid, MUTEX_SEM, SETVAL, 1) == -1 ||
        semctl(semid, COOK_SEM, SETVAL, 0) == -1 ||
        semctl(semid, WAITER_U_SEM, SETVAL, 0) == -1 ||
        semctl(semid, WAITER_V_SEM, SETVAL, 0) == -1 ||
        semctl(semid, WAITER_W_SEM, SETVAL, 0) == -1 ||
        semctl(semid, WAITER_X_SEM, SETVAL, 0) == -1 ||
        semctl(semid, WAITER_Y_SEM, SETVAL, 0) == -1) {
        perror("semctl failed");
        exit(1);
    }
    
    // Initialize shared memory
    int *shm;
    if ((shm = (int *)shmat(shmid, NULL, 0)) == (int *)-1) {
        perror("shmat failed");
        exit(1);
    }
    
    // Initialize values
    shm[TIME_OFFSET] = 0;               // Time (minutes after 11:00am)
    shm[EMPTY_TABLES_OFFSET] = 10;     // Number of empty tables
    shm[WAITER_NUM_OFFSET] = 0;        // Waiter number to serve next customer
    shm[PENDING_ORDERS_OFFSET] = 0;    // Number of pending orders
    
    // Initialize cook queue
    shm[COOK_QUEUE_OFFSET] = 0;        // Front index
    shm[COOK_QUEUE_OFFSET + 1] = 0;    // Back index
    
    // Initialize waiter queues
    for (int i = 0; i < NUM_WAITERS; i++) {
        int waiter_offset = WAITER_U_OFFSET + 200 * i;
        shm[waiter_offset + WAITER_FR_OFFSET] = 0;          // No food ready
        shm[waiter_offset + WAITER_PO_OFFSET] = 0;          // No pending orders
        shm[waiter_offset + WAITER_QUEUE_FRONT_OFFSET] = 0; // Queue front
        shm[waiter_offset + WAITER_QUEUE_BACK_OFFSET] = 0;  // Queue back
    }
    
    // Detach from shared memory
    if (shmdt(shm) == -1) {
        perror("shmdt failed");
        exit(1);
    }
    
    // Fork cook C
    if ((pid_c = fork()) < 0) {
        perror("Fork failed");
        exit(1);
    } else if (pid_c == 0) {
        // Child process (cook C)
        cmain(0);
        exit(0);
    }
    
    // Fork cook D
    if ((pid_d = fork()) < 0) {
        perror("Fork failed");
        exit(1);
    } else if (pid_d == 0) {
        // Child process (cook D)
        cmain(1);
        exit(0);
    }
    
    // Wait for cook processes to terminate
    waitpid(pid_c, NULL, 0);
    waitpid(pid_d, NULL, 0);
    
    return 0;
}