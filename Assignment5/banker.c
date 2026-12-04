// Assignment 5 - Question 1

#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>

#include <string.h>
#include <strings.h>
#include <errno.h>
#include <limits.h>

#define INPUT_FILE "sample_in_banker.txt"
#define LINE_LEN   1024

// initialize data structures
static int  n_customers = 0;     /* n = number of customers (threads)   */
static int  n_resources = 0;     /* m = number of resource types        */

static int  *total;              /* total instances of each type [m]    */
static int  *available;          /* available[j]          [m]           */
static int **maximum;            /* maximum[i][j]         [n][m]        */
static int **allocation;         /* allocation[i][j]      [n][m]        */
static int **need;               /* need[i][j] = max - allocation       */

// thread synchronization
static pthread_mutex_t lock      = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t  turn_cond = PTHREAD_COND_INITIALIZER;
static int  *safe_seq;           /* safe sequence computed for Run      */
static int   turn = 0;           /* position in safe_seq allowed to run */

typedef struct {
    int customer;                /* customer number                     */
    int position;                /* its position in the safe sequence   */
} thread_arg_t;

// memory allocation helper functions
static void *xmalloc(size_t size)
{
    void *p = malloc(size);
    if (p == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    return p;
}

static int **alloc_matrix(int rows, int cols)
{
    int **m = xmalloc(sizeof(int *) * rows);
    for (int i = 0; i < rows; i++) {
        m[i] = xmalloc(sizeof(int) * cols);
        memset(m[i], 0, sizeof(int) * cols);
    }
    return m;
}

static void free_matrix(int **m, int rows)
{
    if (m == NULL)
        return;
    for (int i = 0; i < rows; i++)
        free(m[i]);
    free(m);
}

// non negative int parser helper function
static int parse_nonneg_int(const char *s, int *out)
{
    char *end;
    long v;

    if (s == NULL || *s == '\0')
        return -1;
    errno = 0;
    v = strtol(s, &end, 10);
    if (errno != 0 || *end != '\0' || v < 0 || v > INT_MAX)
        return -1;
    *out = (int)v;
    return 0;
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

// read input file helper function
static int read_input_file(const char *filename)
{
    FILE *fp = fopen(filename, "r");
    char line[LINE_LEN];
    int rows = 0;

    if (fp == NULL) {
        fprintf(stderr, "Error: cannot open input file \"%s\"\n", filename);
        return -1;
    }

    // count the number of rows with values = the number of customers
    while (fgets(line, sizeof(line), fp) != NULL) {
        if (strspn(line, " \t\r\n") != strlen(line))
            rows++;
    }
    if (rows == 0) {
        fprintf(stderr, "Error: input file \"%s\" is empty\n", filename);
        fclose(fp);
        return -1;
    }

    n_customers = rows;
    maximum     = alloc_matrix(n_customers, n_resources);
    allocation  = alloc_matrix(n_customers, n_resources);
    need        = alloc_matrix(n_customers, n_resources);

    // parse the resource values of each customer
    rewind(fp);
    int i = 0;
    while (i < n_customers && fgets(line, sizeof(line), fp) != NULL) {
        if (strspn(line, " \t\r\n") == strlen(line))
            continue;                       /* skip blank lines */

        int j = 0;
        char *tok = strtok(line, ", \t\r\n");
        while (tok != NULL) {
            int value;
            if (j >= n_resources) {
                fprintf(stderr,
                        "Error: customer %d in \"%s\" has more than %d "
                        "resource values (the number given on the command line)\n",
                        i, filename, n_resources);
                fclose(fp);
                return -1;
            }
            if (parse_nonneg_int(tok, &value) != 0) {
                fprintf(stderr,
                        "Error: invalid value \"%s\" for customer %d in \"%s\"\n",
                        tok, i, filename);
                fclose(fp);
                return -1;
            }
            if (value > total[j]) {
                fprintf(stderr,
                        "Error: customer %d's maximum claim for resource %d (%d) "
                        "exceeds the total instances in the system (%d)\n",
                        i, j, value, total[j]);
                fclose(fp);
                return -1;
            }
            maximum[i][j] = value;
            need[i][j]    = value;              /* allocation starts at 0 */
            j++;
            tok = strtok(NULL, ", \t\r\n");
        }
        if (j != n_resources) {
            fprintf(stderr,
                    "Error: customer %d in \"%s\" has %d resource values, "
                    "but %d resource types were given on the command line\n",
                    i, filename, j, n_resources);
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
    int *work   = xmalloc(sizeof(int) * n_resources);
    int *finish = xmalloc(sizeof(int) * n_customers);
    int  count  = 0;

    // Steps 1 documented: work = available, finish[i] = false
    memcpy(work, available, sizeof(int) * n_resources);
    memset(finish, 0, sizeof(int) * n_customers);

    // Step 2 documented: Find i where finish[i] == false and need_i <= Work
    int progress = 1;
    while (progress && count < n_customers) {
        progress = 0;
        for (int i = 0; i < n_customers; i++) {
            if (finish[i])
                continue;

            int can_finish = 1;
            for (int j = 0; j < n_resources; j++) {
                if (need[i][j] > work[j]) {
                    can_finish = 0;
                    break;
                }
            }

            // Step 3 documented: When there is no more finish[i] == false
            // then work = work + allocation_i, finish[i] = true
            if (can_finish) {
                for (int j = 0; j < n_resources; j++)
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
    return count == n_customers;
}

/* ------------------------------------------------------------------ */
/* Parse "<customer> <r1> ... <rm>" from the remaining strtok tokens. */
/* Returns 0 on success, -1 (after printing an error) on failure.     */
/* ------------------------------------------------------------------ */
static int parse_customer_and_vector(const char *cmd, int *customer, int *vec)
{
    char *tok = strtok(NULL, " \t\r\n");

    if (tok == NULL) {
        printf("Error: %s needs a customer number followed by %d resource values.\n"
               "Usage: %s <customer 0-%d>", cmd, n_resources, cmd, n_customers - 1);
        for (int j = 0; j < n_resources; j++)
            printf(" <r%d>", j + 1);
        printf("\n");
        return -1;
    }
    if (parse_nonneg_int(tok, customer) != 0 || *customer >= n_customers) {
        printf("Error: invalid customer number \"%s\". It must be an integer "
               "from 0 to %d.\n", tok, n_customers - 1);
        return -1;
    }

    int j = 0;
    while ((tok = strtok(NULL, " \t\r\n")) != NULL) {
        if (j >= n_resources) {
            printf("Error: too many resource values. Expected exactly %d.\n",
                   n_resources);
            return -1;
        }
        if (parse_nonneg_int(tok, &vec[j]) != 0) {
            printf("Error: invalid resource value \"%s\". Resource values must "
                   "be non-negative integers.\n", tok);
            return -1;
        }
        j++;
    }
    if (j != n_resources) {
        printf("Error: expected %d resource values but got %d.\n",
               n_resources, j);
        return -1;
    }
    return 0;
}

// RQ command for Resource-Request Algorithm
static void request_resources(void)
{
    int  customer;
    int *request = xmalloc(sizeof(int) * n_resources);

    if (parse_customer_and_vector("RQ", &customer, request) != 0) {
        free(request);
        return;
    }

    pthread_mutex_lock(&lock);

    // Step 1 documented: request_i <= need_i, otherwise raise since process requests more than total available
    for (int j = 0; j < n_resources; j++) {
        if (request[j] > need[customer][j]) {
            printf("Error: Customer %d has requested more than the total available for resource %d. "
                   "(Requested %d, still need %d.) Request is denied.\n",
                   customer, j, request[j], need[customer][j]);
            pthread_mutex_unlock(&lock);
            free(request);
            return;
        }
    }

    // Step 2 documented: request_i <= available, otherwise request must wait
    for (int j = 0; j < n_resources; j++) {
        if (request[j] > available[j]) {
            // printf("Resources are not available for resource %d "
            //        "(requested %d, available %d). Customer %d must wait. "
            //        "Request is denied.\n",
            //        j, request[j], available[j], customer);

            printf("Error: The instances that customer %d request for resource %d is currently unavailable.\n"
                    "(Requested %d, still need %d.) This request must wait. Request is denied.\n",
                    customer, j, request[j], available[j]);
            pthread_mutex_unlock(&lock);
            free(request);
            return;
        }
    }

    // Step 3 documented: pretend to allocate
    // to check whether request leaves system in a safe or unsafe state
    for (int j = 0; j < n_resources; j++) {
        available[j] -= request[j];
        allocation[customer][j] += request[j];
        need[customer][j] -= request[j];
    }

    // when request leaves system in a SAFE state and hence request is satisfied
    if (is_safe(NULL)) {
        printf("State is safe, and request is satisfied\n");
    } else {
        // when request leaves system in an UNSAFE state and hence request is denied
        for (int j = 0; j < n_resources; j++) {
            available[j] += request[j];
            allocation[customer][j] -= request[j];
            need[customer][j] += request[j];
        }
        printf("State is unsafe, and request is denied\n");
    }

    pthread_mutex_unlock(&lock);
    free(request);
}

// RL command for Resource Release, after a request is granted so that its thread can finish running
static void release_resources(void)
{
    int customer;
    int *release = xmalloc(sizeof(int) * n_resources);

    if (parse_customer_and_vector("RL", &customer, release) != 0) {
        free(release);
        return;
    }

    pthread_mutex_lock(&lock);

    for (int j = 0; j < n_resources; j++) {
        if (release[j] > allocation[customer][j]) {
            printf("Error: Customer %d cannot release %d instances of resource %d.\n"
                    "It currently holds %d.\n",
                    customer, release[j], j, allocation[customer][j]);
            pthread_mutex_unlock(&lock);
            free(release);
            return;
        }
    }

    for (int j = 0; j < n_resources; j++) {
        available[j] += release[j];
        allocation[customer][j] -= release[j];
        need[customer][j] += release[j];
    }
    printf("The resources have been released successfully.\n");

    pthread_mutex_unlock(&lock);
    free(release);
}

// Status command for printing the resources current status
static void print_status(void)
{
    pthread_mutex_lock(&lock);
    printf("Available Resources:\n");
    print_vector(available, n_resources);
    printf("Maximum Resources:\n");
    print_matrix(maximum, n_customers, n_resources);
    printf("Allocated Resources:\n");
    print_matrix(allocation, n_customers, n_resources);
    printf("Need Resources:\n");
    print_matrix(need, n_customers, n_resources);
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
    print_vector(allocation[c], n_resources);
    printf("\tNeeded: ");
    print_vector(need[c], n_resources);
    printf("\tAvailable: ");
    print_vector(available, n_resources);

    // customer thread requests remaining needs
    for (int j = 0; j < n_resources; j++) {
        available[j] -= need[c][j];
        allocation[c][j] += need[c][j];
        need[c][j] = 0;
    }

    printf("\tThread has started\n");
    printf("\tThread has finished\n");
    printf("\tThread is releasing resources\n");

    // customer thread releases the resources it holds
    for (int j = 0; j < n_resources; j++) {
        available[j] += allocation[c][j];
        allocation[c][j]  = 0;
        need[c][j] = maximum[c][j];
    }

    // update new status for the available array
    printf("\tNew Available: ");
    print_vector(available, n_resources);
    fflush(stdout);

    // move on to the next customer thread
    turn++;
    pthread_cond_broadcast(&turn_cond);
    pthread_mutex_unlock(&lock);

    return NULL;
}

// function to find the safe sequence
// the execution order of running customer threads follow this safe sequence
static void run_customers(void)
{
    pthread_mutex_lock(&lock);
    int safe = is_safe(safe_seq);
    if (!safe) {
        pthread_mutex_unlock(&lock);
        printf("The current state is unsafe; no safe sequence exists, "
               "so the threads cannot be run.\n");
        return;
    }

    printf("Safe Sequence is: ");
    print_vector(safe_seq, n_customers);
    turn = 0;
    pthread_mutex_unlock(&lock);

    pthread_t *tids = xmalloc(sizeof(pthread_t) * n_customers);
    thread_arg_t *args = xmalloc(sizeof(thread_arg_t) * n_customers);
    int created = 0;

    for (int k = 0; k < n_customers; k++) {
        args[k].customer = safe_seq[k];
        args[k].position = k;
        if (pthread_create(&tids[k], NULL, customer_thread, &args[k]) != 0) {
            perror("pthread_create");
            break;
        }
        created++;
    }

    if (created < n_customers) {
        // unblock busy waiting customer  threads
        pthread_mutex_lock(&lock);
        fprintf(stderr, "Error: could not create all threads.\n");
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

    if (argc < 2) {
        fprintf(stderr, "Usage: %s <r1> <r2> ... <rm>\n"
                        "Example: %s 10 5 7 8\n", argv[0], argv[0]);
        return EXIT_FAILURE;
    }

    // initialize the available array from the command line inputs
    n_resources = argc - 1;
    total     = xmalloc(sizeof(int) * n_resources);
    available = xmalloc(sizeof(int) * n_resources);
    for (int j = 0; j < n_resources; j++) {
        if (parse_nonneg_int(argv[j + 1], &available[j]) != 0) {
            fprintf(stderr, "Error: \"%s\" is not a valid number of resources. "
                            "Use non-negative integers.\n", argv[j + 1]);
            return EXIT_FAILURE;
        }
        total[j] = available[j];
    }

    // initialize maximum array (max needs) from the INPUT_FILE 
    if (read_input_file(INPUT_FILE) != 0)
        return EXIT_FAILURE;
    safe_seq = xmalloc(sizeof(int) * n_customers);
    printf("Number of Customers: %d\n", n_customers);
    printf("Currently Available resources: ");
    print_vector(available, n_resources);
    printf("Maximum resources from file:\n");
    print_matrix(maximum, n_customers, n_resources);

    // command loop, break when Enter Command: Exit
    for (;;) {
        printf("Enter Command: ");
        fflush(stdout);
    
        // // double enter is treated like Exit
        // if (fgets(line, sizeof(line), stdin) == NULL) {
        //     printf("\n");
        //     break;
        // }

        
        char *cmd = strtok(line, " \t\r\n");
        if (cmd == NULL) {
            printf("Invalid input, use one of RQ, RL, Status, Run, Exit\n");
            continue;
        }

        if (strcasecmp(cmd, "RQ") == 0) {
            request_resources();
        } else if (strcasecmp(cmd, "RL") == 0) {
            release_resources();
        } else if (strcasecmp(cmd, "Status") == 0 ||
                   strcasecmp(cmd, "Run") == 0 ||
                   strcasecmp(cmd, "Exit") == 0) {
            if (strtok(NULL, " \t\r\n") != NULL) {
                printf("Error: %s takes no arguments.\n", cmd);
                continue;
            }
            if (strcasecmp(cmd, "Status") == 0)
                print_status();
            else if (strcasecmp(cmd, "Run") == 0)
                run_customers();
            else
                break;
        } else {
            printf("Invalid input, use one of RQ, RL, Status, Run, Exit\n");
        }
    }

    free(total);
    free(available);
    free(safe_seq);
    free_matrix(maximum, n_customers);
    free_matrix(allocation, n_customers);
    free_matrix(need, n_customers);
    pthread_mutex_destroy(&lock);
    pthread_cond_destroy(&turn_cond);

    return EXIT_SUCCESS;
}