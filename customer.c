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
#define CLOSING_TIME 240 // 4 hours (240 minutes) after opening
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

int shmid, semid;

// Customer process function
void cmain(int customer_id, int arrival_time, int count) {
    int *shm;
    char time_str[20];
    int waiter_num, waiter_id, waiter_offset;
    int waiter_sem;
    int back;
    int order_time;
    int empty_tables;
    // int closing = 0;
    
    // Attach to shared memory
    if ((shm = (int *)shmat(shmid, NULL, 0)) == (int *)-1) {
        perror("shmat failed");
        exit(1);
    }
    
    // Lock shared memory
    struct sembuf sem_lock = {MUTEX_SEM, -1, 0};
    semop(semid, &sem_lock, 1);
    
    // Update simulation time if necessary
    if (shm[TIME_OFFSET] < arrival_time) {
        shm[TIME_OFFSET] = arrival_time;
    }
    
    // Get current time (for printing)
    get_current_time(shm[TIME_OFFSET], time_str);
    
    // Print arrival message
    printf("%s Customer %d arrives (count = %d)\n", time_str, customer_id, count);
    
    // Check if restaurant is already closing (after 3:00pm)
    if (shm[TIME_OFFSET] >= CLOSING_TIME) {
        printf("%s                         Customer %d leaves (late arrival)\n", time_str, customer_id);
        
        // Unlock shared memory
        struct sembuf sem_unlock = {MUTEX_SEM, 1, 0};
        semop(semid, &sem_unlock, 1);
        
        // Detach from shared memory
        if (shmdt(shm) == -1) {
            perror("shmdt failed");
            exit(1);
        }
        
        exit(0);
    }
    
    // Check if there's an empty table
    empty_tables = shm[EMPTY_TABLES_OFFSET];
    
    if (empty_tables <= 0) {
        printf("%s                         Customer %d leaves (no empty table)\n", time_str, customer_id);
        
        // Unlock shared memory
        struct sembuf sem_unlock = {MUTEX_SEM, 1, 0};
        semop(semid, &sem_unlock, 1);
        
        // Detach from shared memory
        if (shmdt(shm) == -1) {
            perror("shmdt failed");
            exit(1);
        }
        
        exit(0);
    }
    
    // Occupy a table
    shm[EMPTY_TABLES_OFFSET]--;
    
    // Get waiter to serve this customer
    waiter_num = shm[WAITER_NUM_OFFSET];
    waiter_id = waiter_num % NUM_WAITERS;
    shm[WAITER_NUM_OFFSET] = (waiter_num + 1) % NUM_WAITERS;
    
    // Calculate waiter offset and semaphore
    waiter_offset = WAITER_U_OFFSET + 200 * waiter_id;
    waiter_sem = WAITER_U_SEM + waiter_id;
    
    // Add customer to waiter's queue
    back = shm[waiter_offset + WAITER_QUEUE_BACK_OFFSET];
    shm[waiter_offset + WAITER_QUEUE_START_OFFSET + back * 2] = customer_id;
    shm[waiter_offset + WAITER_QUEUE_START_OFFSET + back * 2 + 1] = count;
    shm[waiter_offset + WAITER_QUEUE_BACK_OFFSET] = (back + 1) % 100;
    
    // Increment pending orders counter for waiter
    shm[waiter_offset + WAITER_PO_OFFSET]++;
    
    // Record order time
    order_time = shm[TIME_OFFSET];
    
    // Signal waiter
    struct sembuf sem_signal_waiter = {waiter_sem, 1, 0};
    semop(semid, &sem_signal_waiter, 1);
    
    // Unlock shared memory
    struct sembuf sem_unlock = {MUTEX_SEM, 1, 0};
    semop(semid, &sem_unlock, 1);
    
    // Wait until order is placed
    struct sembuf sem_wait_customer = {CUSTOMER_SEM_START + customer_id - 1, -1, 0};
    semop(semid, &sem_wait_customer, 1);
    
    // Lock shared memory
    semop(semid, &sem_lock, 1);
    
    // Get current time
    get_current_time(shm[TIME_OFFSET], time_str);
    
    // Print order placed message
    printf("%s     Customer %d: Order placed to Waiter %c\n", 
           time_str, customer_id, 'U' + waiter_id);
    
    // Unlock shared memory
    semop(semid, &sem_unlock, 1);
    
    // Wait until food is ready
    semop(semid, &sem_wait_customer, 1);
    
    // Lock shared memory
    semop(semid, &sem_lock, 1);
    
    // Get current time
    get_current_time(shm[TIME_OFFSET], time_str);
    
    // Calculate waiting time
    int waiting_time = shm[TIME_OFFSET] - order_time;
    
    // Print food served message
    printf("%s         Customer %d gets food [Waiting time = %d]\n", 
           time_str, customer_id, waiting_time);
    
    // Unlock shared memory
    semop(semid, &sem_unlock, 1);
    
    // Eat food (30 minutes)
    simulate_time_passing(shm, 30);
    
    // Lock shared memory
    semop(semid, &sem_lock, 1);
    
    // Get current time
    get_current_time(shm[TIME_OFFSET], time_str);
    
    // Print finished eating message
    printf("%s             Customer %d finishes eating and leaves\n", time_str, customer_id);
    
    // Release table
    shm[EMPTY_TABLES_OFFSET]++;
    
    // Unlock shared memory
    semop(semid, &sem_unlock, 1);
    
    // Detach from shared memory
    if (shmdt(shm) == -1) {
        perror("shmdt failed");
        exit(1);
    }
    
    exit(0);
}

int main() {
    key_t key;
    int customer_id, arrival_time, count;
    FILE *fp;
    int prev_arrival_time = 0;
    pid_t child_pid;
    int num_customers = 0;
    pid_t *customer_pids;
    int max_customers = 200; // Maximum number of customers
    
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
    
    // Initialize array to store customer PIDs
    customer_pids = (pid_t *)malloc(max_customers * sizeof(pid_t));
    if (customer_pids == NULL) {
        perror("malloc failed");
        exit(1);
    }
    
    // Open customer file
    fp = fopen("customers.txt", "r");
    if (fp == NULL) {
        perror("Failed to open customers.txt");
        exit(1);
    }
    
    // Read customers file and fork customer processes
    while (fscanf(fp, "%d %d %d", &customer_id, &arrival_time, &count) == 3) {
        if (customer_id == -1) {
            break; // End of file marker
        }
        
        // Wait for the time difference before creating next customer
        if (arrival_time > prev_arrival_time) {
            // Get current simulation time
            int *shm;
            if ((shm = (int *)shmat(shmid, NULL, 0)) == (int *)-1) {
                perror("shmat failed");
                exit(1);
            }
            
            simulate_time_passing(shm, arrival_time - prev_arrival_time);
            
            if (shmdt(shm) == -1) {
                perror("shmdt failed");
                exit(1);
            }
        }
        
        prev_arrival_time = arrival_time;
        
        // Fork a child process for this customer
        if ((child_pid = fork()) < 0) {
            perror("Fork failed");
            exit(1);
        } else if (child_pid == 0) {
            // Child process (customer)
            cmain(customer_id, arrival_time, count);
            exit(0); // Child shouldn't reach here
        } else {
            // Parent process
            customer_pids[num_customers++] = child_pid;
        }
    }
    
    fclose(fp);
    
    // Wait for all customer processes to finish
    for (int i = 0; i < num_customers; i++) {
        waitpid(customer_pids[i], NULL, 0);
    }
    
    free(customer_pids);
    
    // Clean up IPC resources
    // Remove semaphores
    if (semctl(semid, 0, IPC_RMID) == -1) {
        perror("semctl failed");
        exit(1);
    }
    
    // Remove shared memory
    if (shmctl(shmid, IPC_RMID, NULL) == -1) {
        perror("shmctl failed");
        exit(1);
    }
    
    return 0;
}