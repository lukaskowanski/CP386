// Memory Allocation Algorithm
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define MAX_INPUT 256
#define MAX_ARGS 4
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
void firstFit(char *name, int size) {
    int start = 0;
    int i = 0;

    for (i = 0; i < count; i++) {
        if (partitions[i].start - start >= size) {
            break;
        }

        start = partitions[i].start + partitions[i].size;
    }

    if (count == MAX_PROCESSES || (i == count && max_memory - start < size)) {
        printf("No hole of sufficient size\n");
        return;
    }

    for (int j = count; j > i; j--) {
        partitions[j] = partitions[j - 1];
    }

    snprintf(partitions[i].name, sizeof(partitions[i].name), "%s", name);
    partitions[i].start = start;
    partitions[i].size = size;
    count++;

    printf("Successfully allocated %d to process %s\n", size, name);
}

// Releasing memory of a process
void release(char *name) {
    for (int i = 0; i < count; i++) {
        if (strcmp(partitions[i].name, name) == 0) {
            printf("Releasing memory of process %s\n", name);
            
            for (int j = i; j < count - 1; j++) {
                partitions[j] = partitions[j + 1];
            }
            count--;

            printf("Successfully released memory of process %s\n", name);
            return;
        }
    }

    printf("Process %s not found\n", name);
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
void status(void) {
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

    printf("The First Fit approach has been implemented and the allocated %d bytes of memory.\n", max_memory);
    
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
                printf("Usage: RQ <process_name> <size>\n");
                continue;
            }

            int size = atoi(args[2]);
            if (size <= 0) {
                printf("Invalid size\n");
                continue;
            }

            if (strcmp(args[3], "F") != 0) {
                printf("Only First Fit (F) is implemented\n");
            }

            firstFit(args[1], size);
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
            status();
        }
        else {
            printf("Invalid command\n");
        }
    }
    
    return 0;
}