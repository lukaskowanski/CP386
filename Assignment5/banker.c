// Assignment 5 - Question 1

#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>

#include <string.h>
#include <strings.h>
#include <errno.h>
#include <limits.h>

#define INPUT_FILE "sample_in_banker.txt"   // assuming input filename is consistent
#define LINE_LEN 1024                       // reading length for each line in the input file

// initialize data structures
static int  n = 0; // n = count of customer thread, each element will be indexed as i
static int  m = 0; // m = count of resource types, each element will be indexed as j

static int *total;          // total instances of each resouce type provided in this system
static int *available;      // total instances of each resource type that are currently available

static int **maximum;       // the maximum needs of each customer thread
                            // maximum[i][j] = the maximum need for resource j of customer i

static int **allocation;    // the allocated instances for each customer thread
                            // allocation[i][j] = the allocated instances of resource j for customer i

static int **need;          // the remaining needs of each customer thread, where needs = maximum - allocation
                            // need[i][j] = the remaining needs for resource j of customer i

// thread synchronization
static pthread_mutex_t lock      = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t  turn_cond = PTHREAD_COND_INITIALIZER;
static int  *safe_seq; // safe sequence for Run
static int   turn = 0; // position of the next customer thread to run in the safe sequence

typedef struct {
    int customer; // customer thread number
    int position; // customer thread position in the safe sequence
} thread_arg_t;

// memory allocation helper functions

// similar to malloc but does not return NULL
// instead return pointer p if success, or print error if fail
static void *xmalloc(size_t size)
{
    void *p = malloc(size);
    if (p == NULL) {
        perror("malloc");
        exit(1);
    }
    return p;
}

// create a 2D matrix of 0s
static int **alloc_matrix(int rows, int cols)
{
    int **matrix = xmalloc(sizeof(int *) * rows);
    for (int i = 0; i < rows; i++) {
        matrix[i] = xmalloc(sizeof(int) * cols);
        memset(matrix[i], 0, sizeof(int) * cols);
    }
    return matrix;
}

// free up a 2D matrix
static void free_matrix(int **matrix, int rows)
{
    if (matrix == NULL)
        return;
    for (int i = 0; i < rows; i++)
        free(matrix[i]);
    free(matrix);
}

// print vector helper function
static void print_vector(const int *v, int len)
{
    for (int j = 0; j < len; j++)
        printf("%d%s", v[j], (j < len - 1) ? " " : "");
    printf("\n");
}

// print matrix helper function
static void print_matrix(int **mat, int rows, int cols)
{
    for (int i = 0; i < rows; i++)
        print_vector(mat[i], cols);
}

// helper function for reading command line input
// check for non-negative input numbers, rejects otherwise
static int parse_number(const char *tok, int *out)
{
    char *end;
    long v;

    errno = 0;
    v = strtol(tok, &end, 10);
    if (end == tok || *end != '\0' || errno == ERANGE || v < 0 || v > INT_MAX)
        return -1;
    *out = (int)v;
    return 0;
}

// read input file helper function
static int read_input_file(const char *filename)
{
    FILE *fp = fopen(filename, "r");
    char line[LINE_LEN];
    int rows = 0;

    if (fp == NULL) {
        printf( "Error: Cannot open input file \"%s\"\n", filename);
        return -1;
    }

    // get customer thead count as the number of rows with values
    while (fgets(line, sizeof(line), fp) != NULL) {
        if (strspn(line, " \t\r\n") != strlen(line))
            rows++;
    }
    if (rows == 0) {
        printf( "Error: Input file \"%s\" is empty\n", filename);
        fclose(fp);
        return -1;
    }

    n = rows;
    maximum = alloc_matrix(n, m);
    allocation = alloc_matrix(n, m);
    need = alloc_matrix(n, m);

    // read the max resource values of each customer thread
    rewind(fp);
    int i = 0;
    while (i < n && fgets(line, sizeof(line), fp) != NULL) {
        // skip blank lines (lines with only whitespaces)
        if (strspn(line, " \t\r\n") == strlen(line))
            continue;

        int j = 0;
        char *tok = strtok(line, ", \t\r\n");
        while (tok != NULL) {
            int value;
            // if (j >= m) {
            //     printf("Error: Customer %d requests more resource types than available\n", i, m);
            //     fclose(fp);
            //     return -1;
            // }
            if (parse_number(tok, &value) != 0) {
                printf("Error: Invalid value found in input file\n");
                fclose(fp);
                return -1;
            }
            // if (value > total[j]) {
            //     printf(
            //             "Error: Customer %d's maximum claim for resource %d (%d) "
            //             "exceeds the total instances (%d) available in  the system\n",
            //             i, j, value, total[j]);
            //     fclose(fp);
            //     return -1;
            // }
            maximum[i][j] = value;
            need[i][j]    = value;
            j++;
            tok = strtok(NULL, ", \t\r\n");
        }
        if (j != m) {
            printf(
                    "Error: Count of resource types from input file (%d) does not match"
                    "with count of resource types from command line (%d)\n",
                    j, m);
            fclose(fp);
            return -1;
        }
        i++;
    }

    fclose(fp);
    return 0;
}

// Safety Algorithm
static int is_safe(int *seq_out)
{
    int *work   = xmalloc(sizeof(int) * m);
    int *finish = xmalloc(sizeof(int) * n);
    int  count  = 0;

    // Step 1 documented: work = available, finish[i] = false
    memcpy(work, available, sizeof(int) * m);
    memset(finish, 0, sizeof(int) * n);

    // Step 2 documented: Find i where finish[i] == false and need_i <= Work
    int progress = 1;
    while (progress && count < n) {
        progress = 0;
        for (int i = 0; i < n; i++) {
            if (finish[i])
                continue;

            int can_finish = 1;
            for (int j = 0; j < m; j++) {
                if (need[i][j] > work[j]) {
                    can_finish = 0;
                    break;
                }
            }

            // Step 3 documented: When there is no more finish[i] == false
            // then work = work + allocation_i, finish[i] = true
            if (can_finish) {
                for (int j = 0; j < m; j++)
                    work[j] += allocation[i][j];
                finish[i] = 1;
                if (seq_out != NULL)
                    seq_out[count] = i;
                count++;
                progress = 1;
            }
        }
    }

    free(work);
    free(finish);

    // Step 4 documented: When finish[i] == true for all i
    // then system is in a safe state
    return count == n;
}

// helper function that prints errors for invalid RQ/RL commands
static void print_format_error(const char *cmd)
{
    printf("Error: %s [customer]", cmd);
    for (int j = 1; j <= m; j++)
        printf(" [resource %d]", j);
    printf("\n");
}

// helper function that checks for valid/invalid input numbers specifically for RQ/RL commands
static int parse_command_numbers(char *args, const char *cmd, int *customer, int *instances) {
    // initialize the first number as the customer thread id
    char *tok = strtok(args, " \t\r\n");
    if (tok == NULL || parse_number(tok, customer) != 0) {
        print_format_error(cmd);
        return -1;
    }

    // read all the following numbers as the resource instances from each request
    int count = 0;
    while ((tok = strtok(NULL, " \t\r\n")) != NULL) {
        int value;
        // raise error when input numbers are invalid
        if (parse_number(tok, &value) != 0) {
            print_format_error(cmd);
            return -1;
        }
        // otherwise read input numbers
        if (count < m)
            instances[count] = value;
        count++;
    }

    // check if command line resource count matches with input file resource count
    if (count != m) {
        print_format_error(cmd);
        return -1;
    }

    // check if command line customer thread id <= customer count n
    if (*customer >= n) {
        printf("Error: Customer thread index must be between 0 and %d\n", n - 1);
        return -1;
    }

    return 0;
}

// RQ command for Resource-Request Algorithm
static void request_resources(int customer, const int *request)
{
    pthread_mutex_lock(&lock);

    // Step 1 documented: request_i <= need_i, otherwise raise since process requests more than total available
    for (int j = 0; j < m; j++) {
        if (request[j] > need[customer][j]) {
            printf("State is unsafe, and request is denied\n");
            printf("Reason: Request requires more resources than its need\n");
            pthread_mutex_unlock(&lock);
            return;
        }
    }

    // Step 2 documented: request_i <= available, otherwise request must wait
    for (int j = 0; j < m; j++) {
        if (request[j] > available[j]) {
            printf("State is unsafe, and request is denied\n");
            printf("Reason: Request requires more resources than currently available\n");
            pthread_mutex_unlock(&lock);
            return;
        }
    }

    // Step 3 documented: pretend to allocate
    // to check whether request leaves system in a safe or unsafe state
    for (int j = 0; j < m; j++) {
        available[j] -= request[j];
        allocation[customer][j] += request[j];
        need[customer][j] -= request[j];
    }

    // when request leaves system in a SAFE state and hence request is satisfied
    if (is_safe(NULL)) {
        printf("State is safe, and request is satisfied\n");
    } else {
        // when request leaves system in an UNSAFE state and hence request is denied
        for (int j = 0; j < m; j++) {
            available[j] += request[j];
            allocation[customer][j] -= request[j];
            need[customer][j] += request[j];
        }
        printf("State is unsafe, and request is denied\n");
        printf("Reason: Request will leave system in an unsafe state\n");
    }

    pthread_mutex_unlock(&lock);
}

// RL command for Resource Release, after a request is granted so that its thread can finish running
static void release_resources(int customer, const int *release)
{
    pthread_mutex_lock(&lock);

    for (int j = 0; j < m; j++) {
        if (release[j] > allocation[customer][j]) {
            printf("Error: Cannot release more resources than allocated\n");
            pthread_mutex_unlock(&lock);
            return;
        }
    }

    for (int j = 0; j < m; j++) {
        available[j] += release[j];
        allocation[customer][j] -= release[j];
        need[customer][j] += release[j];
    }
    printf("The resources have been released successfully.\n");

    pthread_mutex_unlock(&lock);
}

// Status command for printing the resources current status
static void print_status(void)
{
    pthread_mutex_lock(&lock);
    printf("Available Resources:\n");
    print_vector(available, m);
    printf("Maximum Resources:\n");
    print_matrix(maximum, n, m);
    printf("Allocated Resources:\n");
    print_matrix(allocation, n, m);
    printf("Need Resources:\n");
    print_matrix(need, n, m);
    pthread_mutex_unlock(&lock);
}


// every customer thread runs this same function
// where each waits for its turn in safe sequence, requests remaining needs, runs, and releases resources
static void *customer_thread(void *arg)
{
    thread_arg_t *t = (thread_arg_t *)arg;
    int c = t->customer;

    pthread_mutex_lock(&lock);
    while (turn != t->position)
        pthread_cond_wait(&turn_cond, &lock);

    printf("Customer/Thread %d\n", c);
    printf("\tAllocated resources: ");
    print_vector(allocation[c], m);
    printf("\tNeeded: ");
    print_vector(need[c], m);
    printf("\tAvailable: ");
    print_vector(available, m);

    // customer thread requests remaining needs
    for (int j = 0; j < m; j++) {
        available[j] -= need[c][j];
        allocation[c][j] += need[c][j];
        need[c][j] = 0;
    }

    printf("\tThread has started\n");
    printf("\tThread has finished\n");
    printf("\tThread is releasing resources\n");

    // customer thread releases the resources it holds
    for (int j = 0; j < m; j++) {
        available[j] += allocation[c][j];
        allocation[c][j]  = 0;
        need[c][j] = maximum[c][j];
    }

    // update new status for the available array
    printf("\tNew Available: ");
    print_vector(available, m);
    fflush(stdout);

    // move on to the next customer thread
    turn++;
    pthread_cond_broadcast(&turn_cond);
    pthread_mutex_unlock(&lock);
    pthread_exit(NULL);
}

// function to find the safe sequence
// the execution order of running customer threads follow this safe sequence
static void run(void)
{
    pthread_mutex_lock(&lock);
    int safe = is_safe(safe_seq);
    if (!safe) {
        pthread_mutex_unlock(&lock);
        return;
    }

    printf("Safe Sequence is: ");
    print_vector(safe_seq, n);
    turn = 0;
    pthread_mutex_unlock(&lock);

    pthread_t *tids = xmalloc(sizeof(pthread_t) * n);
    thread_arg_t *args = xmalloc(sizeof(thread_arg_t) * n);
    int created = 0;

    for (int k = 0; k < n; k++) {
        args[k].customer = safe_seq[k];
        args[k].position = k;
        if (pthread_create(&tids[k], NULL, customer_thread, &args[k]) != 0) {
            perror("pthread_create");
            break;
        }
        created++;
    }

    if (created < n) {
        // unblock busy waiting customer threads
        pthread_mutex_lock(&lock);
        printf( "Error: could not create all threads.\n");
        pthread_mutex_unlock(&lock);
    }

    for (int k = 0; k < created; k++)
        pthread_join(tids[k], NULL);

    free(tids);
    free(args);
}

// main program
int main(int argc, char *argv[])
{
    char line[LINE_LEN];

    // raise error when command line input does not provide available values
    if (argc < 2) {
        printf("Parameters missing\n");
        printf("Please input: %s <r1> <r2> ... <rm>   (e.g. %s 10 5 7 8)\n", argv[0], argv[0]);
        return 1; // EXIT_FAILURE
    }

    // read available values from command line inputs
    m = argc - 1;
    total     = xmalloc(sizeof(int) * m);
    available = xmalloc(sizeof(int) * m);
    for (int j = 0; j < m; j++) {
        // parse non-negative ints to available matrix
        if (parse_number(argv[j + 1], &available[j]) != 0) {
            printf( "Error: \"%s\" is not a valid number of resources. "
                            "Use non-negative integers.\n", argv[j + 1]);
            free(total);
            free(available);
            return 1; // EXIT_FAILURE
        }
        total[j] = available[j];
    }

    printf("Currently Available resources: ");
    print_vector(available, m);
    fflush(stdout);

    // read maximum (max needs) values from input file
    if (read_input_file(INPUT_FILE) != 0)
        return 1; // EXIT_FAILURE
    safe_seq = xmalloc(sizeof(int) * n);

    printf("Number of Customers: %d\n", n);
    printf("Maximum resources from file:\n");
    print_matrix(maximum, n, m);

    // command loop, break only when Enter Command: Exit
    for (;;) {
        printf("Enter Command: ");
        fflush(stdout);
    
        // stop reading input when EOF is reached
        if (fgets(line, sizeof(line), stdin) == NULL) {
            printf("\n");
            break;
        }

        // skip any leading spaces, then check whether the first 2 letters are RQ or RL
        char *p = line + strspn(line, " \t");
        if (strncasecmp(p, "RQ", 2) == 0 || strncasecmp(p, "RL", 2) == 0) {
            int  is_request = (p[1] == 'Q' || p[1] == 'q');
            const char *name = is_request ? "RQ" : "RL";
            int  customer;
            int *instances = xmalloc(sizeof(int) * m);

            // after the first 2 letters of the command line input
            // read the customer index, then the resource instances of each request
            if (parse_command_numbers(p + 2, name, &customer, instances) == 0) {
                if (is_request)
                    request_resources(customer, instances);
                else
                    release_resources(customer, instances);
            }
            free(instances);
            continue;
        }

        // raise error when Enter Command receives NULL or whitespaces only
        char *cmd = strtok(line, " \t\r\n");
        if (cmd == NULL)
            continue;

        // other than leading by RQ or RL, the first word of the line is the command (Status/Run/Exit)
        if (strcasecmp(cmd, "Status") == 0 ||
            strcasecmp(cmd, "Run") == 0 ||
            strcasecmp(cmd, "Exit") == 0) {
            if (strtok(NULL, " \t\r\n") != NULL) {
                printf("Error: %s takes no arguments.\n", cmd);
                continue;
            }
            if (strcasecmp(cmd, "Status") == 0)
                print_status();
            else if (strcasecmp(cmd, "Run") == 0)
                run();
            else
                break;
        } else {
            printf("Invalid input, use one of RQ, RL, Status, Run, Exit\n");
        }
    }

    // free up allocated memory
    free(total);
    free(available);
    free(safe_seq);
    free_matrix(maximum, n);
    free_matrix(allocation, n);
    free_matrix(need, n);
    pthread_mutex_destroy(&lock);
    pthread_cond_destroy(&turn_cond);
    return 0; // EXIT_SUCCESS
}