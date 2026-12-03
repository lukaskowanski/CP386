// Memory Allocation Algorithm
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define MAX_INPUT 256
#define MAX_ARGS 5
#define MAX_PROCESSES 100

// Allocated partition of memory
typedef struct {
    char name[16];
    int start;
    int size;
} Partition;

Partition partitions[MAX_PROCESSES];
int count = 0;
int max_memory = 0;

// First fit function
// void firstFit(char *name, int size) {
//     int start = 0;
//     int i = 0;

//     for (i = 0; i < count; i++) {
//         if (partitions[i].start - start >= size) {
//             break;
//         }

//         start = partitions[i].start + partitions[i].size;
//     }

//     if (count == MAX_PROCESSES || (i == count && max_memory - start < size)) {
//         printf("No hole of sufficient size\n");
//         return;
//     }

//     for (int j = count; j > i; j--) {
//         partitions[j] = partitions[j - 1];
//     }

//     snprintf(partitions[i].name, sizeof(partitions[i].name), "%s", name);
//     partitions[i].start = start;
//     partitions[i].size = size;
//     count++;

//     printf("Successfully allocated %d to process %s\n", size, name);
// }

// Best fit function
void best_fit(char *name, int size) {
    int holes = 0;
    int start = 0;

    for (int i = 0; i <= count; i++) {
        int end = (i < count) ? partitions[i].start : max_memory;

        if (end > start) {
            holes++;
        }

        if (i < count) {
            start = partitions[i].start + partitions[i].size;
        }
    }

    int best = -1;
    int best_start = 0;
    int best_delta = max_memory + 1;
    int index = 0;
    start = 0;  
    
    for (int i = 0; i <= count; i++) {
        int end = (i < count) ? partitions[i].start : max_memory;

        if (end > start) {
            int delta = end - start- size;

            if (delta >= 0) {
                if (holes > 1) {
                printf("index = %d delta = %d best delta = %d\n", index, delta, best_delta);        
                }           
                if (delta < best_delta) {
                    best = i;
                    best_start = start;
                    best_delta = delta;
                }  
            }  
            index++;
        }

        if (i < count) {
            start = partitions[i].start + partitions[i].size;
        }
    }

    if (best == -1 || count == MAX_PROCESSES) {
        printf("No hole of sufficient size\n");
        return;
    }

    for (int j = count; j > best; j--) {
        partitions[j] = partitions[j - 1];
    }

    snprintf(partitions[best].name, sizeof(partitions[best].name), "%s", name);
    partitions[best].start = best_start;
    partitions[best].size = size;
    count++;

    printf("Successfully allocated %d to process %s\n", size, name);
}

// Coalescing holes after releasing memory (for gradescope)
void coalesce_holes(int index) {
    for (int j = index; j < count - 1; j++) {
        partitions[j] = partitions[j + 1];
    }
    count--;
}

// Releasing memory of a process
void release(char *name) {
    for (int i = 0; i < count; i++) {
        if (strcmp(partitions[i].name, name) == 0) {
            printf("Releasing memory for process %s\n", name);
            
            for (int j = i; j < count - 1; j++) {
                partitions[j] = partitions[j + 1];
            }
            coalesce_holes(i);

            printf("Successfully released memory for process %s\n", name);
            return;
        }
    }

    printf("Unable to release memory for process %s\n", name);
}

// Moving all partitions to the start memory, leaving one hole at the end
void compact(void) {
    int start = 0;

    for (int i = 0; i < count; i++) {
        partitions[i].start = start;
        start += partitions[i].size;
    }

    printf("Compaction process is successful\n");
}

// Status command function
void print_status(void) {
    int allocated = 0;

    for (int i = 0; i < count; i++) {
        allocated += partitions[i].size;
    }

    printf("Partitions [Allocated memory = %d]:\n", allocated);
    for (int i = 0; i < count; i++) {
        printf("Address [%d:%d] Process %s\n", partitions[i].start, partitions[i].start + partitions[i].size - 1, partitions[i].name);
    }

    printf("\nHoles [Free memory = %d]:\n", max_memory - allocated);
    int start = 0;

    for (int i = 0; i <= count; i++) {
        int end = (i < count) ? partitions[i].start : max_memory;

        if (end > start) {
            printf("Address [%d:%d] len = %d\n", start, end - 1, end - start);
        }
        if (i < count) {
            start = partitions[i].start + partitions[i].size;
        }
    }
}

int main(int argc, char *argv[]) {
    if (argc != 2 || atoi(argv[1]) <= 0) {
        printf("Usage: %s <max_memory>\n", argv[0]);
        return 1;
    }
    max_memory = atoi(argv[1]);

    printf("Allocated %d bytes of memory.\n", max_memory);
    
    char input[MAX_INPUT];
    char *args[MAX_ARGS];

    // Program loop
    while (1) {
        printf("allocator>");
        fflush(stdout);

        if (fgets(input, sizeof(input), stdin) == NULL) {
            break;
        }

        int num_args = 0;
        char *token = strtok(input, " \n");

        while (token != NULL && num_args < MAX_ARGS) {
            args[num_args++] = token;
            token = strtok(NULL, " \n");
        }

        if (num_args == 0) {
            continue;
        }

        // Exiting the program
        if (strcmp(args[0], "Exit") == 0) {
            break;
        }

        // RQ command section
        else if (strcmp(args[0], "RQ") == 0) {
            if (num_args != 4) {
                printf("Usage: RQ <process_name> <size> <B>\n");
                continue;
            }

            int size = atoi(args[2]);
            if (size <= 0) {
                printf("Invalid size\n");
                continue;
            }

            if (strcmp(args[3], "B") != 0) {
                printf("Strategy must be Best Fit\n");
                continue;
            }

            best_fit(args[1], size);
        }

        // RL command section
        else if (strcmp(args[0], "RL") == 0) {
            if (num_args != 2) {
                printf("Usage: RL <process_name>\n");
                continue;
            }

            release(args[1]);
        }

        // C command section
        else if (strcmp(args[0], "C") == 0) {
            compact();
        }

        // Status command section
        else if (strcmp(args[0], "Status") == 0) {
            print_status();
        }
        else {
            printf("Invalid command\n");
        }
    }
    
    return 0;
}